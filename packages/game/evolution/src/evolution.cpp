#include <dwe/core/log.hpp>
#include <dwe/game/evolution/evolution.hpp>
#include <dwe/game/evolution/messages.hpp>
#include <dwe/ruleset/ruleset.hpp>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "evolution_effects.hpp"

namespace dwe::game::evolution {

namespace {

// How many checks a span makes at one counter value.
struct HourChecks {
  std::int32_t hour = 0;
  std::int64_t frames = 0;
};

// The checks of a span by counter value, oldest first. partner_impl.c: tickConditions runs once a
// frame of the game clock, and clock.c: tickGameClock raises the counter on the frame an hour
// begins, so that frame already checks the new value. Counter values below 0 are not checked.
std::vector<HourChecks> checksOf(const CheckSpan& span, std::int32_t timer) {
  const std::int64_t perHour = std::max<std::int64_t>(span.framesPerHour, 1);
  std::int64_t left = std::max<std::int64_t>(span.frames, 1);
  std::vector<HourChecks> checks;
  for (std::int32_t hour = timer; left > 0 && (hour == timer || hour >= 0); --hour) {
    const std::int64_t room =
        hour == timer ? std::clamp<std::int64_t>(span.frameInHour + 1, 1, perHour) : perHour;
    const std::int64_t frames = std::min(left, room);
    checks.push_back({.hour = hour, .frames = frames});
    left -= frames;
  }
  std::ranges::reverse(checks);
  return checks;
}

// The checks that every form and item the rules name is in the tables.
class RuleIdCheck {
public:
  explicit RuleIdCheck(const EvolutionTables& tables) : tables_(&tables) {}

  void form(std::string_view id, std::string_view where) {
    if (!error_ && !tables_->find(id)) {
      error_ = core::Error{messages::formatMessage(messages::UnknownForm, where, id)};
    }
  }

  void forms(const std::vector<std::string>& ids, std::string_view where) {
    for (const std::string& id : ids) {
      form(id, where);
    }
  }

  [[nodiscard]] const std::optional<core::Error>& error() const { return error_; }

private:
  const EvolutionTables* tables_;
  std::optional<core::Error> error_;
};

std::optional<core::Error> checkRuleIds(const EvolutionRules& rules,
                                        const EvolutionTables& tables) {
  RuleIdCheck check{tables};
  for (const auto& [baby, target] : rules.babyTargets) {
    check.form(baby, messages::BabyTargetsWhere);
    check.form(target, messages::BabyTargetsWhere);
  }
  check.form(rules.fallback.rookieTarget, messages::FallbackWhere);
  if (!rules.fallback.babyTarget.empty()) {
    check.form(rules.fallback.babyTarget, messages::FallbackBabyWhere);
  }
  for (const auto* specials : {&rules.specials.wakeUp, &rules.specials.praiseScold}) {
    for (const SpecialRule& special : *specials) {
      check.form(special.target, messages::SpecialWhere);
      check.forms(special.from, messages::SpecialWhere);
    }
  }
  for (const auto& [item, target] : rules.items.fixed) {
    check.form(target, messages::ItemsWhere);
  }
  check.forms(rules.statGains.scaledTargets, messages::ScaledWhere);
  check.forms(rules.rebirth.babies, messages::RebirthWhere);
  return check.error();
}

// A data lint: the babies that only reach an in-training form through fallback.baby_target.
void warnBabiesWithoutTarget(const EvolutionRules& rules, const EvolutionTables& tables) {
  for (const Species species : tables.allSpecies()) {
    if (tables.levelOf(species) != Level::Baby ||
        rules.babyTargets.contains(tables.idOf(species)) ||
        std::ranges::any_of(tables.pathTargets(species), [&](Species target) {
          return tables.levelOf(target) == Level::InTraining;
        })) {
      continue;
    }
    core::logWarning("{}",
                     messages::formatMessage(messages::BabyWithoutTarget, tables.idOf(species),
                                             rules.fallback.babyTarget.empty()
                                                 ? std::string_view{"nothing"}
                                                 : std::string_view{rules.fallback.babyTarget}));
  }
}

std::int32_t fieldValue(SpecialField field, const EvolutionInputs& inputs,
                        const EvolutionTables& tables, const PraiseScold& event) {
  switch (field) {
  case SpecialField::Level:
    return static_cast<std::int32_t>(tables.levelOf(inputs.species));
  case SpecialField::EvolutionTimer:
    return inputs.evolutionTimer;
  case SpecialField::Discipline:
    return inputs.discipline;
  case SpecialField::Happiness:
    return inputs.happiness;
  case SpecialField::Tiredness:
    return inputs.tiredness;
  case SpecialField::Battles:
    return inputs.battles;
  case SpecialField::Defense:
    return inputs.stats.defense;
  case SpecialField::Map:
    // Compared by id in holds.
    return 0;
  case SpecialField::DisciplineBefore:
    return event.disciplineBefore;
  case SpecialField::HappinessBefore:
    return event.happinessBefore;
  }
  return 0;
}

bool needsEvent(SpecialField field) {
  return field == SpecialField::DisciplineBefore || field == SpecialField::HappinessBefore;
}

bool compares(const SpecialRequirement& requirement, std::int32_t value) {
  return requirement.comparison == Comparison::Equals ? value == requirement.value
                                                      : value >= requirement.value;
}

bool holds(const SpecialRequirement& requirement, const EvolutionInputs& inputs,
           const EvolutionTables& tables, const PraiseScold& event) {
  if (requirement.field == SpecialField::Map) {
    return !inputs.map.empty() && inputs.map == requirement.mapId;
  }
  return compares(requirement, fieldValue(requirement.field, inputs, tables, event));
}

} // namespace

Evolution::Evolution(EvolutionRules rules, EvolutionTables tables,
                     std::unique_ptr<EvolutionSelection> selection,
                     std::unique_ptr<RequirementScoring> scoring)
    : rules_(std::move(rules)), tables_(std::move(tables)), selection_(std::move(selection)),
      scoring_(std::move(scoring)) {}

core::Result<Evolution> Evolution::create(EvolutionRules rules, EvolutionTables tables,
                                          std::unique_ptr<EvolutionSelection> selection,
                                          std::unique_ptr<RequirementScoring> scoring) {
  if (auto problem = checkRuleIds(rules, tables); problem) {
    return std::unexpected{*problem};
  }
  if (auto moves = checkMoveClasses(rules, tables.moves()); !moves) {
    return std::unexpected{moves.error()};
  }
  warnBabiesWithoutTarget(rules, tables);
  return Evolution{std::move(rules), std::move(tables), std::move(selection), std::move(scoring)};
}

core::Result<Evolution> Evolution::load(const assets::VirtualFileSystem& vfs,
                                        const ruleset::Ruleset& ruleset) {
  auto section = ruleset.requireSection(EvolutionSection);
  if (!section) {
    return std::unexpected{section.error()};
  }
  auto rules = readEvolutionRules(ruleset);
  if (!rules) {
    return std::unexpected{rules.error()};
  }
  auto selection = selectionStrategies().create(**section, SelectionKey);
  if (!selection) {
    return std::unexpected{selection.error()};
  }
  auto scoring = scoringStrategies().create(**section, ScoringKey);
  if (!scoring) {
    return std::unexpected{scoring.error()};
  }
  auto tables = EvolutionTables::load(vfs, ruleset);
  if (!tables) {
    return std::unexpected{tables.error()};
  }
  return create(std::move(*rules), std::move(*tables), std::move(*selection), std::move(*scoring));
}

std::optional<std::int32_t> Evolution::checkHours(Level level) const {
  switch (level) {
  case Level::Baby:
    return rules_.checkHours.baby;
  case Level::InTraining:
    return rules_.checkHours.inTraining;
  case Level::Rookie:
    return rules_.checkHours.rookie;
  case Level::Champion:
    return rules_.checkHours.champion;
  case Level::None:
  case Level::Ultimate:
    return std::nullopt;
  }
  return std::nullopt;
}

std::optional<std::int32_t> Evolution::checkHoursFor(Species species) const {
  const Level level = tables_.levelOf(species);
  if (level == Level::Ultimate) {
    // The Mega step (an option): an Ultimate that is not a Mega checks again from its hours.
    const ruleset::MegaStep* step = tables_.megaStep();
    if (step != nullptr && !tables_.isMega(species)) {
      return step->checkHours;
    }
    return std::nullopt;
  }
  return checkHours(level);
}

Species Evolution::require(std::string_view id) const {
  return tables_.find(id).value_or(0);
}

Species Evolution::mapped(Species from, Species target) const {
  if (!naturalMap_ || tables_.isMega(target)) {
    return target;
  }
  return naturalMap_(from, target);
}

std::optional<Species> Evolution::naturalTarget(const EvolutionInputs& inputs,
                                                const EvolutionState& state,
                                                ruleset::Random& random) const {
  const auto hours = checkHoursFor(inputs.species);
  if (!hours || inputs.evolutionTimer < *hours) {
    return std::nullopt;
  }
  return selection_->select(
      {.tables = &tables_, .rules = &rules_, .inputs = &inputs, .state = &state, .random = &random},
      *scoring_);
}

std::optional<RequirementReport> Evolution::report(const EvolutionInputs& inputs,
                                                   const EvolutionState& state,
                                                   Species target) const {
  return scoring_->report(
      {.tables = &tables_, .rules = &rules_, .inputs = &inputs, .state = &state}, target);
}

EvolutionOutlook Evolution::outlook(const EvolutionInputs& inputs,
                                    const EvolutionState& state) const {
  const Level level = tables_.levelOf(inputs.species);
  EvolutionOutlook outlook;
  outlook.species = inputs.species;
  outlook.level = level;
  outlook.evolutionTimer = inputs.evolutionTimer;
  outlook.checkHours = checkHoursFor(inputs.species);
  if (!outlook.checkHours) {
    return outlook;
  }
  const EvolutionQuery query{
      .tables = &tables_, .rules = &rules_, .inputs = &inputs, .state = &state};
  outlook.next = selection_->select(query, *scoring_);
  if (outlook.next) {
    outlook.next = mapped(inputs.species, *outlook.next);
  }
  if (level == Level::Baby) {
    outlook.fixedTarget = outlook.next;
    return outlook;
  }
  for (const Species target : tables_.pathTargets(inputs.species)) {
    if (auto scored = scoring_->report(query, target)) {
      scored->target = mapped(inputs.species, target);
      outlook.targets.push_back(std::move(*scored));
    }
  }
  if (level == Level::Rookie) {
    outlook.fallback = tables_.find(rules_.fallback.rookieTarget);
    if (outlook.fallback) {
      outlook.fallback = mapped(inputs.species, *outlook.fallback);
    }
    outlook.fallbackHours = rules_.fallback.rookieHours;
  }
  return outlook;
}

// evolution.c: handleSpecialEvolutions: one roll for every rule; the last rule that holds wins.
std::optional<Species> Evolution::specialTarget(const std::vector<SpecialRule>& specials,
                                                const EvolutionInputs& inputs,
                                                const std::optional<PraiseScold>& event,
                                                ruleset::Random& random) const {
  if (!inputs.tamerFree) {
    return std::nullopt;
  }
  const std::int32_t roll = random.below(rules_.specials.rollLimit);
  const PraiseScold noEvent{};
  std::optional<Species> target;
  for (const SpecialRule& special : specials) {
    const bool rolled = !special.rollBelow || roll < *special.rollBelow;
    const bool fromMatches =
        special.from.empty() || std::ranges::any_of(special.from, [&](const std::string& from) {
          return tables_.find(from) == inputs.species;
        });
    const bool scoldMatches = !special.scolded || (event && event->scolded);
    const bool requirementsHold =
        std::ranges::all_of(special.requirements, [&](const SpecialRequirement& need) {
          return (!needsEvent(need.field) || event) &&
                 holds(need, inputs, tables_, event.value_or(noEvent));
        });
    if (rolled && fromMatches && scoldMatches && requirementsHold) {
      target = require(special.target);
    }
  }
  return target;
}

std::optional<Species> Evolution::timerSpecialTarget(const EvolutionInputs& inputs,
                                                     std::optional<Species> normal,
                                                     std::int64_t frames,
                                                     ruleset::Random& random) const {
  const TimerSpecialRule& onTimer = rules_.specials.praiseScoldOnTimer;
  if (static_cast<std::int32_t>(tables_.levelOf(inputs.species)) != onTimer.level ||
      inputs.evolutionTimer != onTimer.hours) {
    return normal;
  }
  // partner_impl.c: tickConditions calls handleSpecialEvolutions(3) on every frame of that hour,
  // each with its own roll, until one gives a form. The original lets a failed special replace the
  // normal target too; here the normal one stays.
  for (std::int64_t frame = 0; frame < frames; ++frame) {
    if (const auto special =
            specialTarget(rules_.specials.praiseScold, inputs, std::nullopt, random)) {
      core::logDebug("[port:evolution] tickConditions (partner_impl.c:2123): special at {} h on "
                     "check {} of {}: {}",
                     inputs.evolutionTimer, frame + 1, frames, tables_.idOf(*special));
      return special;
    }
    if (normal) {
      return normal;
    }
  }
  return normal;
}

NaturalCheck Evolution::checkNatural(const EvolutionInputs& inputs, const EvolutionState& state,
                                     const CheckSpan& span, ruleset::Random& random) const {
  const std::int32_t timer = inputs.evolutionTimer;
  for (const HourChecks& checks : checksOf(span, timer)) {
    const std::int32_t hour = checks.hour;
    EvolutionInputs atHour = inputs;
    atHour.evolutionTimer = hour;
    std::optional<Species> target;
    EvolutionReason reason = EvolutionReason::Normal;
    if (inputs.tamerFree) {
      const auto normal = naturalTarget(atHour, state, random);
      target = timerSpecialTarget(atHour, normal, checks.frames, random);
      if (target != normal) {
        reason = EvolutionReason::Special;
      } else if (target) {
        target = mapped(inputs.species, *target);
      }
    }
    if (target) {
      if (auto evolution = evolve(atHour, *target, reason); evolution) {
        core::logDebug("[port:evolution] tickConditions (partner_impl.c:2111): {} -> {} at {} h",
                       tables_.idOf(inputs.species), tables_.idOf(evolution->target), hour);
        // The hours crossed after the one it evolved at still count.
        evolution->evolutionTimer += timer - hour;
        return {.evolutionTimer = evolution->evolutionTimer, .evolution = evolution};
      }
    }
  }
  return {.evolutionTimer = timer, .evolution = std::nullopt};
}

std::optional<EvolutionResult> Evolution::fillVirusBar(const EvolutionInputs& inputs,
                                                       const EvolutionState& /*state*/) const {
  if (!inputs.virusForm || inputs.species == *inputs.virusForm) {
    return std::nullopt;
  }
  return evolve(inputs, *inputs.virusForm, EvolutionReason::Virus);
}

std::optional<EvolutionResult> Evolution::wakeUp(const EvolutionInputs& inputs,
                                                 const EvolutionState& /*state*/,
                                                 ruleset::Random& random) const {
  const auto target = specialTarget(rules_.specials.wakeUp, inputs, std::nullopt, random);
  if (!target) {
    return std::nullopt;
  }
  return evolve(inputs, *target, EvolutionReason::Special);
}

std::optional<EvolutionResult> Evolution::praiseOrScold(const EvolutionInputs& inputs,
                                                        const EvolutionState& /*state*/,
                                                        const PraiseScold& event,
                                                        ruleset::Random& random) const {
  const auto target = specialTarget(rules_.specials.praiseScold, inputs, event, random);
  if (!target) {
    return std::nullopt;
  }
  return evolve(inputs, *target, EvolutionReason::Special);
}

std::optional<EvolutionResult> Evolution::useItem(const EvolutionInputs& inputs,
                                                  const EvolutionState& /*state*/,
                                                  std::string_view item) const {
  if (const auto fixed = rules_.items.fixed.find(item); fixed != rules_.items.fixed.end()) {
    return evolve(inputs, require(fixed->second), EvolutionReason::Item);
  }
  const auto target = tables_.itemTarget(item);
  if (!target) {
    return std::nullopt;
  }
  const auto targetLevel = static_cast<std::int32_t>(tables_.levelOf(*target));
  if (targetLevel - rules_.items.levelStep !=
      static_cast<std::int32_t>(tables_.levelOf(inputs.species))) {
    return std::nullopt;
  }
  return evolve(inputs, *target, EvolutionReason::Item);
}

std::optional<EvolutionResult> Evolution::returnFromVirus(const EvolutionInputs& inputs,
                                                          const EvolutionState& /*state*/) const {
  if (!inputs.virusBackup) {
    return std::nullopt;
  }
  return evolve(inputs, inputs.virusBackup->species, EvolutionReason::Script);
}

std::optional<EvolutionResult> Evolution::evolveByScript(const EvolutionInputs& inputs,
                                                         const EvolutionState& /*state*/,
                                                         Species target) const {
  return evolve(inputs, target, EvolutionReason::Script);
}

std::optional<EvolutionResult> Evolution::evolveByCheat(const EvolutionInputs& inputs,
                                                        const EvolutionState& /*state*/,
                                                        Species target) const {
  const StatReference* reference = tables_.cheatReference(target);
  if (reference == nullptr) {
    return std::nullopt;
  }
  const EvolutionEffects effects{rules_, tables_};
  EvolutionResult result = effects.apply(inputs, target, *reference, EvolutionReason::Script);
  fightWithFirstMove(result);
  return result;
}

void Evolution::fightWithFirstMove(EvolutionResult& result) const {
  // A form whose specialty teaches none of its moves (some enemies' and characters') still fights
  // with a technique: the first known move of its list.
  const SpeciesData* form = tables_.species(result.target);
  if (form == nullptr || result.learnedMove || result.equippedMoves.front()) {
    return;
  }
  for (std::size_t slot = 0; slot < form->moves.size(); ++slot) {
    const std::optional<std::string>& move = form->moves.at(slot);
    if (move && tables_.moves().find(*move) != nullptr) {
      result.learnedMove = move;
      result.equippedMoves.front() = static_cast<std::int32_t>(slot);
      return;
    }
  }
}

std::optional<EvolutionResult> Evolution::rebirth(const EvolutionInputs& inputs,
                                                  ruleset::Random& random) const {
  const std::vector<std::string>& babies = rules_.rebirth.babies;
  if (babies.empty()) {
    return std::nullopt;
  }
  const auto egg = static_cast<std::size_t>(random.below(static_cast<std::int32_t>(babies.size())));
  const Species baby = require(babies.at(egg));
  const StatReference* reference = tables_.statReference(baby);
  return EvolutionEffects::rebirth(inputs, reference == nullptr ? baby : reference->loads);
}

std::optional<EvolutionResult> Evolution::evolve(const EvolutionInputs& inputs, Species target,
                                                 EvolutionReason reason) const {
  if (!tables_.drawable(target)) {
    return std::nullopt;
  }
  const StatReference* reference = tables_.statReference(target);
  if (reference == nullptr || tables_.species(reference->loads) == nullptr) {
    return std::nullopt;
  }
  const EvolutionEffects effects{rules_, tables_};
  EvolutionResult result = effects.apply(inputs, target, *reference, reason);
  // The fallback forms (all_species) are enemies' species: they fight as the developer's evolve
  // makes them.
  if (tables_.yields(target)) {
    fightWithFirstMove(result);
  }
  return result;
}

} // namespace dwe::game::evolution
