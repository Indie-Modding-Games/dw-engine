#pragma once

#include <CoreError.hpp>
#include <EvolutionInputs.hpp>
#include <EvolutionSpecies.hpp>
#include <SpeciesExtra.hpp>

#include <map>
#include <optional>
#include <set>

namespace dwe::game::evolution {

// The gates, the fallback targets and the Mega step of a ruleset's species patches
// (ruleset/species_extra.hpp); the patches of the tables themselves are applied before they are
// built.
class EvolutionExtra {
public:
  // An id the species lack is an error.
  static core::Result<EvolutionExtra> read(const ruleset::SpeciesExtra& extra,
                                           const SpeciesCatalogue& species);

  // The gate of a target, or nullptr: the target is not scored while it is closed.
  [[nodiscard]] const ruleset::SpeciesGate* gate(Species target) const;

  // The Ultimate to Mega step, or nullptr when the ruleset has none.
  [[nodiscard]] const ruleset::MegaStep* megaStep() const {
    return megaStep_ ? &*megaStep_ : nullptr;
  }

  // Whether a species is a Mega of the Mega step: it counts as Ultimate for every other rule.
  [[nodiscard]] bool isMega(Species species) const { return megas_.contains(species); }
  // Whether a target is a fallback one (all_species): the natural check picks it only when none of
  // the original's targets passes (apps/docs/modules/game/extra-evolutions.md).
  [[nodiscard]] bool yields(Species target) const { return yielding_.contains(target); }

private:
  std::map<Species, ruleset::SpeciesGate> gates_;
  std::optional<ruleset::MegaStep> megaStep_;
  std::set<Species> megas_;
  std::set<Species> yielding_;
};

} // namespace dwe::game::evolution
