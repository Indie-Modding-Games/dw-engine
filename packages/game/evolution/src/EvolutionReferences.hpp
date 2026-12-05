#pragma once

#include <DigimonTable.hpp>
#include <EvolutionInputs.hpp>
#include <EvolutionSpecies.hpp>
#include <EvolutionTable.hpp>

#include <map>
#include <set>
#include <vector>

namespace dwe::game::evolution {

class TableResolver;

// The reference stats of a target (EvoStatsGains) and the form that is really loaded.
struct StatReference {
  BaseStats stats{};
  Species loads = 0;
};

// The reference stats of the evolution targets, and those the developer's evolve loads.
class StatReferences {
public:
  static StatReferences build(const assets::EvolutionTable& evolution, TableResolver& resolver);

  // Finds the developer's evolve's reference of every species with a model: its own row when it
  // loads a known species, else those borrowed from its stand-in (assets::standInRow) for any
  // species with a model, an enemy's or a character's too, which loads the target itself.
  void findCheatReferences(const assets::DigimonTable& digimon, const SpeciesCatalogue& species);

  // The reference stats of a target, or nullptr when the table has no row for it.
  [[nodiscard]] const StatReference* statReference(Species target) const;

  // The reference stats the developer's evolve loads for a target (findCheatReferences). nullptr
  // for a species without a model (no bones), even with a row of its own: the disc's cut forms
  // (WereGarurumon) have rows but nothing to draw.
  [[nodiscard]] const StatReference* cheatReference(Species target) const;

  // Every species the developer's evolve can make the partner (cheatReference), ascending.
  [[nodiscard]] std::vector<Species> cheatTargets() const;

private:
  std::map<Species, StatReference> own_;
  // The modelled species whose own reference loads a known species.
  std::set<Species> ownCheats_;
  // The developer's evolve's references of the species with a model and no row.
  std::map<Species, StatReference> borrowed_;
};

} // namespace dwe::game::evolution
