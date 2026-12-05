#pragma once

#include <DigimonTable.hpp>
#include <EvolutionInputs.hpp>
#include <EvolutionSpecies.hpp>
#include <EvolutionTable.hpp>
#include <ItemEffectTable.hpp>

#include <cstdint>
#include <functional>
#include <map>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace dwe::game::evolution {

class TableResolver;

// "No requirement" in the requirement table.
inline constexpr std::int32_t NoRequirement = -1;
// In a rookie target's requirement, this stat value marks a favoured stat.
inline constexpr std::int32_t FavouredStat = 1;
// The bits of a requirement's flags.
inline constexpr std::int32_t BattlesAreMaximumFlag = 0x01;
inline constexpr std::int32_t CareIsMaximumFlag = 0x10;

// What a Digimon needs to evolve into a target (EvoRequirements), with species resolved.
struct Requirement {
  // The form it must come from for the bonus point, or nothing.
  std::optional<Species> from;
  // Minimum stats (HP and MP divided), or, for a rookie target, FavouredStat on its favoured stats;
  // NoRequirement for none.
  BaseStats minimum;
  std::int32_t careMistakes = NoRequirement;
  std::int32_t weight = NoRequirement;
  std::int32_t discipline = NoRequirement;
  std::int32_t happiness = NoRequirement;
  std::int32_t battles = NoRequirement;
  std::int32_t learnedMoves = NoRequirement;
  bool careIsMaximum = false;
  bool battlesAreMaximum = false;
};

// What evolves into what: the requirements of each target, the chart of each species and the
// evolution items' targets.
class EvolutionRoutes {
public:
  static EvolutionRoutes build(const assets::DigimonTable& digimon,
                               const assets::EvolutionTable& evolution,
                               const assets::ItemEffectTable& itemEffects,
                               const SpeciesCatalogue& species, TableResolver& resolver);

  // The requirement to evolve into a target, or nullptr when the table has no row for it.
  [[nodiscard]] const Requirement* requirement(Species target) const;

  // The targets of a species' evolution chart, in the table's order, without the empty ones.
  [[nodiscard]] std::span<const Species> pathTargets(Species from) const;

  // Itself when modelled, else the chart's origin whose name ends its own (WereGarurumon:
  // Garurumon), else the first modelled origin; a species with neither is returned as it is.
  [[nodiscard]] Species drawnAs(Species species) const;

  // The form an item of the evolution item table leads to, or nothing.
  [[nodiscard]] std::optional<Species> itemTarget(std::string_view item) const;

private:
  std::map<Species, Requirement> requirements_;
  std::map<Species, std::vector<Species>> paths_;
  std::map<Species, Species> drawnAs_;
  std::map<std::string, Species, std::less<>> itemTargets_;
};

} // namespace dwe::game::evolution
