#pragma once

#include <EvolutionInputs.hpp>
#include <EvolutionRules.hpp>
#include <EvolutionTables.hpp>
#include <RulesetRandom.hpp>

#include <cstdint>
#include <optional>
#include <string_view>
#include <vector>

namespace dwe::game::evolution {

// The species with this id; 0 when the tables lack it (create checked every id the rules name).
[[nodiscard]] Species requireSpecies(const EvolutionTables& tables, std::string_view id);

// evolution.c: handleSpecialEvolutions: the form the special rules give, or nothing.
[[nodiscard]] std::optional<Species>
specialTarget(const EvolutionRules& rules, const EvolutionTables& tables,
              const std::vector<SpecialRule>& specials, const EvolutionInputs& inputs,
              const std::optional<PraiseScold>& event, ruleset::Random& random);

// At the special counter hour, the praise and scold rules replace or keep the normal target, once
// for each of the `frames` checks at that hour until one gives a form.
[[nodiscard]] std::optional<Species>
timerSpecialTarget(const EvolutionRules& rules, const EvolutionTables& tables,
                   const EvolutionInputs& inputs, std::optional<Species> normal,
                   std::int64_t frames, ruleset::Random& random);

} // namespace dwe::game::evolution
