#include <CoreLog.hpp>
#include <Evolution.hpp>
#include <EvolutionMessages.hpp>
#include <Ruleset.hpp>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "evolution_effects.hpp"
#include "rules/RuleIdChecks.hpp"
#include "rules/SpecialTargets.hpp"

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

// partner_impl.c: tickConditions' natural target at a counter hour: nothing before the form's
// check hours.
std::optional<Species> naturalTarget(std::optional<std::int32_t> hours, const EvolutionQuery& query,
                                     const NaturalTargets& natural) {
  if (!hours || query.inputs->evolutionTimer < *hours) {
    return std::nullopt;
  }
  return natural.select(query);
}

std::optional<std::int32_t> checkHours(const EvolutionRules& rules, Level level) {
  switch (level) {
  case Level::Baby:
    return rules.checkHours.baby;
  case Level::InTraining:
    return rules.checkHours.inTraining;
  case Level::Rookie:
    return rules.checkHours.rookie;
  case Level::Champion:
    return rules.checkHours.champion;
  case Level::None:
  case Level::Ultimate:
    return std::nullopt;
  }
  return std::nullopt;
}

} // namespace

Evolution::Evolution(EvolutionRules rules, EvolutionTables tables,
                     std::unique_ptr<EvolutionSelection> selection,
                     std::unique_ptr<RequirementScoring> scoring)
    : rules_(std::move(rules)), tables_(std::move(tables)),
      natural_(std::move(selection), std::move(scoring)) {}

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

std::optional<std::int32_t> Evolution::checkHoursFor(Species species) const {
  const Level level = tables_.levelOf(species);
  if (level == Level::Ultimate) {
    // The Mega step (an option): an Ultimate that is not a Mega checks again from its hours.
    const ruleset::MegaStep* step = tables_.extra().megaStep();
    if (step != nullptr && !tables_.extra().isMega(species)) {
      return step->checkHours;
    }
    return std::nullopt;
  }
  return checkHours(rules_, level);
}

std::optional<RequirementReport> Evolution::report(const EvolutionInputs& inputs,
                                                   const EvolutionState& state,
                                                   Species target) const {
  return natural_.report({.tables = &tables_, .rules = &rules_, .inputs = &inputs, .state = &state},
                         target);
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
  outlook.next = natural_.select(query);
  if (outlook.next) {
    outlook.next = natural_.mapped(tables_, inputs.species, *outlook.next);
  }
  if (level == Level::Baby) {
    outlook.fixedTarget = outlook.next;
    return outlook;
  }
  for (const Species target : tables_.pathTargets(inputs.species)) {
    if (auto scored = natural_.report(query, target)) {
      scored->target = natural_.mapped(tables_, inputs.species, target);
      outlook.targets.push_back(std::move(*scored));
    }
  }
  if (level == Level::Rookie) {
    outlook.fallback = tables_.find(rules_.fallback.rookieTarget);
    if (outlook.fallback) {
      outlook.fallback = natural_.mapped(tables_, inputs.species, *outlook.fallback);
    }
    outlook.fallbackHours = rules_.fallback.rookieHours;
  }
  return outlook;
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
      const EvolutionQuery query{.tables = &tables_,
                                 .rules = &rules_,
                                 .inputs = &atHour,
                                 .state = &state,
                                 .random = &random};
      const auto normal = naturalTarget(checkHoursFor(atHour.species), query, natural_);
      target = timerSpecialTarget(rules_, tables_, atHour, normal, checks.frames, random);
      if (target != normal) {
        reason = EvolutionReason::Special;
      } else if (target) {
        target = natural_.mapped(tables_, inputs.species, *target);
      }
    }
    if (target) {
      if (auto evolution = evolveInto(rules_, tables_, atHour, *target, reason); evolution) {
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
  return evolveInto(rules_, tables_, inputs, *inputs.virusForm, EvolutionReason::Virus);
}

std::optional<EvolutionResult> Evolution::wakeUp(const EvolutionInputs& inputs,
                                                 const EvolutionState& /*state*/,
                                                 ruleset::Random& random) const {
  const auto target =
      specialTarget(rules_, tables_, rules_.specials.wakeUp, inputs, std::nullopt, random);
  if (!target) {
    return std::nullopt;
  }
  return evolveInto(rules_, tables_, inputs, *target, EvolutionReason::Special);
}

std::optional<EvolutionResult> Evolution::praiseOrScold(const EvolutionInputs& inputs,
                                                        const EvolutionState& /*state*/,
                                                        const PraiseScold& event,
                                                        ruleset::Random& random) const {
  const auto target =
      specialTarget(rules_, tables_, rules_.specials.praiseScold, inputs, event, random);
  if (!target) {
    return std::nullopt;
  }
  return evolveInto(rules_, tables_, inputs, *target, EvolutionReason::Special);
}

std::optional<EvolutionResult> Evolution::useItem(const EvolutionInputs& inputs,
                                                  const EvolutionState& /*state*/,
                                                  std::string_view item) const {
  if (const auto fixed = rules_.items.fixed.find(item); fixed != rules_.items.fixed.end()) {
    return evolveInto(rules_, tables_, inputs, requireSpecies(tables_, fixed->second),
                      EvolutionReason::Item);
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
  return evolveInto(rules_, tables_, inputs, *target, EvolutionReason::Item);
}

std::optional<EvolutionResult> Evolution::returnFromVirus(const EvolutionInputs& inputs,
                                                          const EvolutionState& /*state*/) const {
  if (!inputs.virusBackup) {
    return std::nullopt;
  }
  return evolveInto(rules_, tables_, inputs, inputs.virusBackup->species, EvolutionReason::Script);
}

std::optional<EvolutionResult> Evolution::evolveByScript(const EvolutionInputs& inputs,
                                                         const EvolutionState& /*state*/,
                                                         Species target) const {
  return evolveInto(rules_, tables_, inputs, target, EvolutionReason::Script);
}

std::optional<EvolutionResult> Evolution::evolveByCheat(const EvolutionInputs& inputs,
                                                        const EvolutionState& /*state*/,
                                                        Species target) const {
  const StatReference* reference = tables_.references().cheatReference(target);
  if (reference == nullptr) {
    return std::nullopt;
  }
  const EvolutionEffects effects{rules_, tables_};
  EvolutionResult result = effects.apply(inputs, target, *reference, EvolutionReason::Script);
  fightWithFirstMove(tables_, result);
  return result;
}

std::optional<EvolutionResult> rebirth(const Evolution& evolution, const EvolutionInputs& inputs,
                                       ruleset::Random& random) {
  const std::vector<std::string>& babies = evolution.rules().rebirth.babies;
  if (babies.empty()) {
    return std::nullopt;
  }
  const auto egg = static_cast<std::size_t>(random.below(static_cast<std::int32_t>(babies.size())));
  const Species baby = requireSpecies(evolution.tables(), babies.at(egg));
  const StatReference* reference = evolution.tables().statReference(baby);
  return EvolutionEffects::rebirth(inputs, reference == nullptr ? baby : reference->loads);
}

} // namespace dwe::game::evolution
