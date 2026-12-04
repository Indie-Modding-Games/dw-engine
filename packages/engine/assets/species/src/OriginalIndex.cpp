#include <OriginalIndex.hpp>
#include <SpeciesCatalog.hpp>
#include <SpeciesId.hpp>

#include <limits>

namespace dwe::species {

OriginalIndex::OriginalIndex(const SpeciesCatalog& catalog) {
  for (const CatalogSpecies& species : catalog.species()) {
    if (species.original) {
      add(species.original->index, species.definition.id.contentId());
    }
  }
}

OriginalIndex::OriginalIndex(const assets::DigimonTable& table) {
  for (const assets::DigimonRow& row : table.digimon) {
    if (const auto id = SpeciesId::parse(row.id); id && id->isOriginal()) {
      add(row.index, row.id);
    }
  }
}

bool OriginalIndex::add(std::int32_t number, std::string id) {
  if (ids_.contains(number) || numbers_.contains(id)) {
    return false;
  }
  numbers_.emplace(id, number);
  ids_.emplace(number, std::move(id));
  return true;
}

std::optional<std::string_view> OriginalIndex::idOf(std::int64_t number) const {
  if (number < 0 || number > std::numeric_limits<std::int32_t>::max()) {
    return std::nullopt;
  }
  const auto found = ids_.find(static_cast<std::int32_t>(number));
  return found == ids_.end() ? std::nullopt : std::optional<std::string_view>{found->second};
}

std::optional<std::int32_t> OriginalIndex::numberOf(std::string_view id) const {
  const auto found = numbers_.find(id);
  return found == numbers_.end() ? std::nullopt : std::optional{found->second};
}

} // namespace dwe::species
