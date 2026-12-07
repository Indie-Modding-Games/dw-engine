#include <DigimonTable.hpp>
#include <SpeciesCatalog.hpp>
#include <SpeciesEgg.hpp>
#include <SpeciesLoadReport.hpp>

#include <format>
#include <optional>
#include <string>
#include <string_view>

namespace dwe::species {

namespace {

// The sounds a species left out, and a `like` the species table lacks: it plays the generic ones.
void addSoundNotes(const SpeciesPacks& packs, const assets::DigimonTable& table,
                   std::vector<CatalogNote>& notes) {
  for (const SpeciesFolder& folder : packs.species()) {
    const std::string species = folder.id().contentId();
    for (const SpeciesSoundProblem& problem : folder.sounds().problems) {
      notes.push_back({.kind = CatalogNoteKind::Sound,
                       .what = std::format("{} sound {}", species, problem.key),
                       .why = problem.why});
    }
    const std::optional<std::string>& like = folder.definition().sounds.like;
    if (like && table.find(*like) == nullptr) {
      notes.push_back({.kind = CatalogNoteKind::Sound,
                       .what = std::format("{} sounds", species),
                       .why = std::format("like {}: no such base species", *like)});
    }
  }
}

} // namespace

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
  const EggSelection eggs = installedEggs(*catalog, *table);
  notes.insert(notes.end(), eggs.leftOut.begin(), eggs.leftOut.end());
  addSoundNotes(packs, *table, notes);
  return notes;
}

} // namespace dwe::species
