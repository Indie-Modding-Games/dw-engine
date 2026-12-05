#include <EvolutionReferences.hpp>
#include <EvolutionTables.hpp>

#include "tables/TableResolver.hpp"

namespace dwe::game::evolution {

namespace {

// The reference the developer's evolve borrows for a modelled species with no row: a partner
// form's own reference stands in, one whose evolution loads a known species.
const StatReference* borrowedReference(const assets::DigimonTable& digimon,
                                       const assets::DigimonRow& row,
                                       const StatReferences& references,
                                       const SpeciesCatalogue& species) {
  const auto hasReference = [&](const assets::DigimonRow& candidate) {
    const StatReference* reference = references.statReference(candidate.index);
    return levelFrom(candidate.level) != Level::None && reference != nullptr &&
           species.species(reference->loads) != nullptr;
  };
  const assets::DigimonRow* standIn = assets::standInRow(digimon, row, hasReference);
  return standIn == nullptr ? nullptr : references.statReference(standIn->index);
}

} // namespace

StatReferences StatReferences::build(const assets::EvolutionTable& evolution,
                                     TableResolver& resolver) {
  StatReferences references;
  for (const assets::EvolutionStatsGainEntry& row : evolution.statsGains) {
    const auto target = ownerOf(resolver.species(row.target, EvolutionTableRole), row.index, 0);
    if (const auto loads = resolver.species(row.targetDigimon, EvolutionTableRole);
        target && loads) {
      references.own_.insert_or_assign(*target, StatReference{.stats = {.hp = row.hp,
                                                                        .mp = row.mp,
                                                                        .offense = row.offense,
                                                                        .defense = row.defense,
                                                                        .speed = row.speed,
                                                                        .brains = row.brains},
                                                              .loads = *loads});
    }
  }
  return references;
}

void StatReferences::findCheatReferences(const assets::DigimonTable& digimon,
                                         const SpeciesCatalogue& species) {
  ownCheats_.clear();
  borrowed_.clear();
  for (const assets::DigimonRow& row : digimon.digimon) {
    if (const StatReference* own = statReference(row.index); own != nullptr) {
      if (species.drawable(row.index) && species.species(own->loads) != nullptr) {
        ownCheats_.insert(row.index);
      }
      continue;
    }
    if (row.boneCount <= 0) {
      continue;
    }
    if (const StatReference* borrowed = borrowedReference(digimon, row, *this, species)) {
      borrowed_.insert_or_assign(row.index,
                                 StatReference{.stats = borrowed->stats, .loads = row.index});
    }
  }
}

const StatReference* StatReferences::statReference(Species target) const {
  const auto found = own_.find(target);
  return found == own_.end() ? nullptr : &found->second;
}

const StatReference* StatReferences::cheatReference(Species target) const {
  if (ownCheats_.contains(target)) {
    return statReference(target);
  }
  const auto borrowed = borrowed_.find(target);
  return borrowed == borrowed_.end() ? nullptr : &borrowed->second;
}

std::vector<Species> StatReferences::cheatTargets() const {
  std::set<Species> targets{ownCheats_};
  for (const auto& entry : borrowed_) {
    targets.insert(entry.first);
  }
  return {targets.begin(), targets.end()};
}

} // namespace dwe::game::evolution
