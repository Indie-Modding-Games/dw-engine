#include "StoryOriginalSpecies.hpp"

#include <SpeciesId.hpp>

namespace dwe::session {

species::OriginalIndex storyOriginalIndex(const assets::DigimonTable& table) {
  species::OriginalIndex index;
  for (const assets::DigimonRow& row : table.digimon) {
    if (const auto id = species::SpeciesId::parse(row.id); id && id->isOriginal()) {
      index.add(row.index, row.id);
    }
  }
  return index;
}

} // namespace dwe::session
