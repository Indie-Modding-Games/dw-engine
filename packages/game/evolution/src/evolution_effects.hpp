#pragma once

#include <EvolutionInputs.hpp>
#include <EvolutionResult.hpp>
#include <EvolutionRules.hpp>
#include <EvolutionState.hpp>
#include <EvolutionTables.hpp>

#include <cstdint>
#include <optional>
#include <string>

namespace dwe::game::evolution {

// What evolving into a target does to the partner (evl.c: EVL_applyEvolution, EVL_scaleBaseStats):
// stats, weight, counters, lifetime, the move it learns and its equipped moves. The stats are not
// capped here: the partner caps the change when it adds it (EVL_clampBaseStats).
class EvolutionEffects {
public:
  EvolutionEffects(const EvolutionRules& rules, const EvolutionTables& tables)
      : rules_(&rules), tables_(&tables) {}

  // The result of evolving into `target`, whose reference row is `reference`.
  [[nodiscard]] EvolutionResult apply(const EvolutionInputs& inputs, Species target,
                                      const StatReference& reference, EvolutionReason reason) const;

  // The result of a rebirth as `baby` (evolution.c: reincarnatePartner): only the form and the
  // moves change.
  [[nodiscard]] static EvolutionResult rebirth(const EvolutionInputs& inputs, Species baby);

private:
  // Whether the target scales the stats instead of gaining (EVL_scaleBaseStats).
  [[nodiscard]] bool scalesStats(const EvolutionInputs& inputs, Species target) const;
  [[nodiscard]] static BaseStats rebuiltStats(const EvolutionInputs& inputs);
  [[nodiscard]] BaseStats scaledStats(const BaseStats& stats, const StatReference& reference) const;
  [[nodiscard]] BaseStats gainedStats(const BaseStats& stats, const BaseStats& reference) const;
  [[nodiscard]] std::int32_t gainedStat(std::int32_t stat, std::int32_t reference) const;
  [[nodiscard]] std::int32_t tamerLevelChance(Level level) const;
  // Whether the partner is in the virus form its inputs name.
  [[nodiscard]] static bool inVirusForm(const EvolutionInputs& inputs);

  // The move the new form learns: the weakest of its first specialty's block.
  [[nodiscard]] std::optional<std::string> learnedMove(const SpeciesData& form) const;
  [[nodiscard]] EquippedMoves equippedMoves(const SpeciesData& form,
                                            const std::optional<std::string>& learned) const;

  const EvolutionRules* rules_;
  const EvolutionTables* tables_;
};

// A form that learns no technique and has none equipped learns and equips the first known move of
// its list.
void fightWithFirstMove(const EvolutionTables& tables, EvolutionResult& result);

// Applies EVL_applyEvolution's rules for a target: nothing for a target without a model or without
// reference stats that load a known species.
[[nodiscard]] std::optional<EvolutionResult> evolveInto(const EvolutionRules& rules,
                                                        const EvolutionTables& tables,
                                                        const EvolutionInputs& inputs,
                                                        Species target, EvolutionReason reason);

} // namespace dwe::game::evolution
