#include "LoopAim.hpp"

#include <cstddef>

namespace dwe::sim::looptest {
namespace {

// The stat a requirement asks for when it asks for exactly one.
std::optional<partner::Stat> onlyStatOf(const evolution::Requirement& requirement) {
  std::optional<partner::Stat> only;
  const auto minimums = minimumsOf(requirement);
  for (const partner::Stat stat : partner::AllStats) {
    if (minimums.at(static_cast<std::size_t>(stat)) == evolution::NoRequirement) {
      continue;
    }
    if (only) {
      return std::nullopt;
    }
    only = stat;
  }
  return only;
}

} // namespace

std::array<std::int32_t, partner::StatCount> minimumsOf(const evolution::Requirement& requirement) {
  const evolution::BaseStats& minimum = requirement.minimum;
  return {minimum.hp, minimum.mp, minimum.offense, minimum.defense, minimum.speed, minimum.brains};
}

std::optional<AimedForm> aimedFormOf(const evolution::EvolutionTables& tables,
                                     evolution::Species from) {
  for (const evolution::Species target : tables.pathTargets(from)) {
    const evolution::Requirement* requirement = tables.routes().requirement(target);
    if (requirement == nullptr) {
      continue;
    }
    const auto stat = onlyStatOf(*requirement);
    const bool asksBattles =
        requirement->battles != evolution::NoRequirement && !requirement->battlesAreMaximum;
    const bool asksDiscipline = requirement->discipline != evolution::NoRequirement;
    if (stat && *stat != partner::Stat::Hp && *stat != partner::Stat::Mp &&
        (asksBattles || asksDiscipline) && requirement->careIsMaximum) {
      return AimedForm{.form = target, .stat = *stat, .requirement = requirement};
    }
  }
  return std::nullopt;
}

std::int32_t pointsFor(const evolution::Requirement& requirement,
                       const evolution::EvolutionRules& rules, const partner::PartnerState& state,
                       partner::Stat stat) {
  const std::int32_t careMistakes = state.evolution.careMistakes;
  const bool care = requirement.careIsMaximum ? careMistakes <= requirement.careMistakes
                                              : careMistakes >= requirement.careMistakes;
  const std::int32_t margin = rules.requirements.weightMargin;
  const bool weight =
      requirement.weight - margin <= state.weight && state.weight <= requirement.weight + margin;
  const bool stats =
      state.stats.base[stat] >= minimumsOf(requirement).at(static_cast<std::size_t>(stat));
  const bool battles = requirement.battles != evolution::NoRequirement &&
                       !requirement.battlesAreMaximum &&
                       state.evolution.battles >= requirement.battles;
  const bool discipline = requirement.discipline != evolution::NoRequirement &&
                          state.mood.discipline >= requirement.discipline;
  return static_cast<std::int32_t>(care) + static_cast<std::int32_t>(weight) +
         static_cast<std::int32_t>(stats) + static_cast<std::int32_t>(battles || discipline);
}

std::optional<Course> courseFor(const partner::TrainingRules& training, partner::Stat stat) {
  for (const partner::TrainingPlace& place : training.places) {
    for (const partner::TrainingCourse& course : place.courses) {
      if (course.aptitude == stat) {
        return Course{.place = place.id, .course = &course};
      }
    }
  }
  return std::nullopt;
}

} // namespace dwe::sim::looptest
