#include <EvolutionSpecies.hpp>

#include <cstddef>
#include <utility>

#include "tables/TableResolver.hpp"

namespace dwe::game::evolution {

SpeciesCatalogue SpeciesCatalogue::build(const assets::DigimonTable& digimon,
                                         const assets::RaiseTable& raise, TableResolver& resolver) {
  SpeciesCatalogue catalogue;
  for (const assets::DigimonRow& entry : digimon.digimon) {
    SpeciesData data{.id = entry.id,
                     .level = levelFrom(entry.level),
                     .firstSpecialty = entry.special.front(),
                     .moves = {},
                     .defaultWeight = 0};
    for (std::size_t slot = 0; slot < entry.moves.size(); ++slot) {
      data.moves.at(slot) = resolver.move(entry.moves.at(slot), entry.id);
    }
    if (const assets::RaiseRow* raised = raise.find(entry.id); raised != nullptr) {
      data.defaultWeight = raised->defaultWeight;
    }
    catalogue.byId_.insert_or_assign(entry.id, entry.index);
    catalogue.species_.insert_or_assign(entry.index, std::move(data));
    if (entry.boneCount > 0) {
      catalogue.modelled_.insert(entry.index);
    }
  }
  return catalogue;
}

void SpeciesCatalogue::borrowMoves(const assets::DigimonTable& digimon,
                                   const std::function<bool(Species)>& hasOwnReference) {
  for (const assets::DigimonRow& row : digimon.digimon) {
    if (row.boneCount <= 0 || hasOwnReference(row.index)) {
      continue;
    }
    const assets::DigimonRow* mover =
        assets::listsMoves(row) ? nullptr : assets::standInRow(digimon, row, assets::listsMoves);
    if (mover != nullptr && species_.contains(row.index) && species_.contains(mover->index)) {
      species_.at(row.index).moves = species_.at(mover->index).moves;
    }
  }
}

const SpeciesData* SpeciesCatalogue::species(Species species) const {
  const auto found = species_.find(species);
  return found == species_.end() ? nullptr : &found->second;
}

Level SpeciesCatalogue::levelOf(Species species) const {
  const SpeciesData* data = this->species(species);
  return data == nullptr ? Level::None : data->level;
}

std::optional<Species> SpeciesCatalogue::find(std::string_view id) const {
  const auto found = byId_.find(id);
  if (found == byId_.end()) {
    return std::nullopt;
  }
  return found->second;
}

std::string_view SpeciesCatalogue::idOf(Species species) const {
  const SpeciesData* data = this->species(species);
  return data == nullptr ? std::string_view{} : std::string_view{data->id};
}

std::vector<Species> SpeciesCatalogue::allSpecies() const {
  std::vector<Species> all;
  all.reserve(species_.size());
  for (const auto& entry : species_) {
    all.push_back(entry.first);
  }
  return all;
}

} // namespace dwe::game::evolution
