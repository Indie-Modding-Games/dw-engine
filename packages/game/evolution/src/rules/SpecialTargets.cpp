#include "rules/SpecialTargets.hpp"

#include <CoreLog.hpp>

#include <algorithm>
#include <string>

namespace dwe::game::evolution {

namespace {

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

Species requireSpecies(const EvolutionTables& tables, std::string_view id) {
  return tables.find(id).value_or(0);
}

// evolution.c: handleSpecialEvolutions: one roll for every rule; the last rule that holds wins.
std::optional<Species> specialTarget(const EvolutionRules& rules, const EvolutionTables& tables,
                                     const std::vector<SpecialRule>& specials,
                                     const EvolutionInputs& inputs,
                                     const std::optional<PraiseScold>& event,
                                     ruleset::Random& random) {
  if (!inputs.tamerFree) {
    return std::nullopt;
  }
  const std::int32_t roll = random.below(rules.specials.rollLimit);
  const PraiseScold noEvent{};
  std::optional<Species> target;
  for (const SpecialRule& special : specials) {
    const bool rolled = !special.rollBelow || roll < *special.rollBelow;
    const bool fromMatches =
        special.from.empty() || std::ranges::any_of(special.from, [&](const std::string& from) {
          return tables.find(from) == inputs.species;
        });
    const bool scoldMatches = !special.scolded || (event && event->scolded);
    const bool requirementsHold =
        std::ranges::all_of(special.requirements, [&](const SpecialRequirement& need) {
          return (!needsEvent(need.field) || event) &&
                 holds(need, inputs, tables, event.value_or(noEvent));
        });
    if (rolled && fromMatches && scoldMatches && requirementsHold) {
      target = requireSpecies(tables, special.target);
    }
  }
  return target;
}

std::optional<Species> timerSpecialTarget(const EvolutionRules& rules,
                                          const EvolutionTables& tables,
                                          const EvolutionInputs& inputs,
                                          std::optional<Species> normal, std::int64_t frames,
                                          ruleset::Random& random) {
  const TimerSpecialRule& onTimer = rules.specials.praiseScoldOnTimer;
  if (static_cast<std::int32_t>(tables.levelOf(inputs.species)) != onTimer.level ||
      inputs.evolutionTimer != onTimer.hours) {
    return normal;
  }
  // partner_impl.c: tickConditions calls handleSpecialEvolutions(3) on every frame of that hour,
  // each with its own roll, until one gives a form. The original lets a failed special replace the
  // normal target too; here the normal one stays.
  for (std::int64_t frame = 0; frame < frames; ++frame) {
    if (const auto special = specialTarget(rules, tables, rules.specials.praiseScold, inputs,
                                           std::nullopt, random)) {
      core::logDebug("[port:evolution] tickConditions (partner_impl.c:2123): special at {} h on "
                     "check {} of {}: {}",
                     inputs.evolutionTimer, frame + 1, frames, tables.idOf(*special));
      return special;
    }
    if (normal) {
      return normal;
    }
  }
  return normal;
}

} // namespace dwe::game::evolution
