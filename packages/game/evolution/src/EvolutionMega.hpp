#pragma once

#include <EvolutionInputs.hpp>
#include <EvolutionRules.hpp>
#include <EvolutionTables.hpp>

#include <optional>

// The Mega level (6, community species only) and the Mega step of the hidden content
// (apps/docs/modules/game/evolution.md, «Mega level»).
namespace dwe::game::evolution {

// Whether a species is a Mega: of level 6, or one of the Mega step's, which stays level 5.
[[nodiscard]] bool isMega(const EvolutionTables& tables, Species species);

// The numbers of the step to a Mega: the ruleset's Mega step, else the rules' Mega level.
[[nodiscard]] std::optional<MegaRules> megaRules(const EvolutionTables& tables,
                                                 const std::optional<MegaRules>& level);

// The step an Ultimate that is not a Mega checks again with: with the Mega step, every one; with
// the Mega level alone, one whose paths lead to a Mega. Nothing for any other species.
[[nodiscard]] std::optional<MegaRules> megaCheckOf(const EvolutionTables& tables, Species species,
                                                   const std::optional<MegaRules>& level);

} // namespace dwe::game::evolution
