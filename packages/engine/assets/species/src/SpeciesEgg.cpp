#include <SpeciesEgg.hpp>

namespace dwe::species {

core::Result<std::string> hatchOf(const SpeciesDefinition& egg,
                                  std::span<const SpeciesEdge> edges) {
  if (edges.size() != 1 || edges.front().from != egg.id.contentId()) {
    return core::fail("an egg has one `to:` edge, the baby it hatches into, and no `from:`");
  }
  if (edges.front().requirements != EdgeRequirements{}) {
    return core::fail("an egg hatches with no `requires`");
  }
  return edges.front().to;
}

EggSelection installedEggs(const SpeciesCatalog& catalog, const assets::DigimonTable& table) {
  return catalog.eggs([&](std::string_view baby) {
    const assets::DigimonRow* row = table.find(baby);
    return row != nullptr && row->level == BabyLevel;
  });
}

} // namespace dwe::species
