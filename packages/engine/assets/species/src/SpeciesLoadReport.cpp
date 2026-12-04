#include <SpeciesCatalog.hpp>
#include <SpeciesLoadReport.hpp>
#include <dwe/assets/digimon_table.hpp>

#include <string_view>

namespace dwe::species {

std::vector<CatalogNote> speciesLoadNotes(const SpeciesPacks& packs,
                                          const assets::VirtualFileSystem& files) {
  std::vector<CatalogNote> notes;
  for (const SpeciesLeftOut& left : packs.leftOut()) {
    notes.push_back({.kind = CatalogNoteKind::Disabled, .what = left.folder, .why = left.reason});
  }
  auto catalog = SpeciesCatalog::read(files);
  if (!catalog) {
    notes.push_back(
        {.kind = CatalogNoteKind::Disabled, .what = "species", .why = catalog.error().message});
    return notes;
  }
  notes.insert(notes.end(), catalog->notes().begin(), catalog->notes().end());
  const auto table = assets::loadDigimonTable(files, *assets::AssetId::parse("data/digimon"));
  if (!table) {
    notes.push_back(
        {.kind = CatalogNoteKind::Disabled, .what = "species", .why = table.error().message});
    return notes;
  }
  const EdgeSelection selection =
      catalog->activeEdges([&](std::string_view id) { return table->find(id) != nullptr; });
  notes.insert(notes.end(), selection.pruned.begin(), selection.pruned.end());
  return notes;
}

} // namespace dwe::species
