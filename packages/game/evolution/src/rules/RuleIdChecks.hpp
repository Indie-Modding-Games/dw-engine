#pragma once

#include <CoreError.hpp>
#include <EvolutionRules.hpp>
#include <EvolutionTables.hpp>

#include <optional>

namespace dwe::game::evolution {

// The ids the rules name that the tables lack, as one error.
[[nodiscard]] std::optional<core::Error> checkRuleIds(const EvolutionRules& rules,
                                                      const EvolutionTables& tables);

// A data lint: the babies that only reach an in-training form through fallback.baby_target.
void warnBabiesWithoutTarget(const EvolutionRules& rules, const EvolutionTables& tables);

} // namespace dwe::game::evolution
