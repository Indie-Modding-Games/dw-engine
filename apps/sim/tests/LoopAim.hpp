#pragma once

#include <EvolutionRules.hpp>
#include <EvolutionTables.hpp>
#include <PartnerState.hpp>
#include <TrainingRules.hpp>

#include <array>
#include <cstdint>
#include <optional>
#include <string>

namespace dwe::sim::looptest {

namespace evolution = game::evolution;
namespace partner = game::partner;

// The minimum stats of a requirement in the partner's stat order (HP and MP already divided, as the
// table has them).
[[nodiscard]] std::array<std::int32_t, partner::StatCount>
minimumsOf(const evolution::Requirement& requirement);

// The care policy aims at the first form of the partner's chart whose points the carer can earn
// without the weight (evolution.c: calculateRequirementScore): it asks for a single stat other than
// HP and MP (which the table compares divided), for care mistakes as a maximum and for discipline
// or a number of battles as its bonus. Training that stat gives the stats point, caring without
// mistakes the care point, and scolding up to that discipline or fighting that many battles the
// bonus point; the weight is left to the meals.
struct AimedForm {
  evolution::Species form = 0;
  partner::Stat stat = partner::Stat::Offense;
  const evolution::Requirement* requirement = nullptr;
};

[[nodiscard]] std::optional<AimedForm> aimedFormOf(const evolution::EvolutionTables& tables,
                                                   evolution::Species from);

// The requirement points the partner scores for a form (evolution.c: calculateRequirementScore):
// care mistakes, weight, stats and the bonus, here only with the discipline and the battles this
// policy plays for (the bonus also counts the source form, happiness and learned moves).
[[nodiscard]] std::int32_t pointsFor(const evolution::Requirement& requirement,
                                     const evolution::EvolutionRules& rules,
                                     const partner::PartnerState& state, partner::Stat stat);

// The training course that trains a stat: the first of the training section's courses with that
// aptitude.
struct Course {
  std::string place;
  const partner::TrainingCourse* course = nullptr;
};

[[nodiscard]] std::optional<Course> courseFor(const partner::TrainingRules& training,
                                              partner::Stat stat);

} // namespace dwe::sim::looptest
