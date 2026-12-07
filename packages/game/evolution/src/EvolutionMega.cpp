#include <EvolutionMega.hpp>

#include <algorithm>

namespace dwe::game::evolution {

bool isMega(const EvolutionTables& tables, Species species) {
  return tables.levelOf(species) == Level::Mega || tables.extra().isMega(species);
}

std::optional<MegaRules> megaRules(const EvolutionTables& tables,
                                   const std::optional<MegaRules>& level) {
  if (const ruleset::MegaStep* step = tables.extra().megaStep()) {
    return MegaRules{.checkHours = step->checkHours,
                     .lifetimeHours = step->lifetimeHours,
                     .tamerLevelChance = step->tamerLevelChance};
  }
  return level;
}

std::optional<MegaRules> megaCheckOf(const EvolutionTables& tables, Species species,
                                     const std::optional<MegaRules>& level) {
  if (tables.levelOf(species) != Level::Ultimate || isMega(tables, species)) {
    return std::nullopt;
  }
  if (tables.extra().megaStep() == nullptr &&
      !std::ranges::any_of(tables.pathTargets(species),
                           [&](Species to) { return isMega(tables, to); })) {
    return std::nullopt;
  }
  return megaRules(tables, level);
}

} // namespace dwe::game::evolution
