#include "InstalledEdges.hpp"

#include <SpeciesCatalog.hpp>
#include <SpeciesEdges.hpp>
#include <dwe/core/log.hpp>
#include <dwe/ruleset/species_extra.hpp>

namespace dwe::ruleset {

core::Result<void> addInstalledEdges(const assets::VirtualFileSystem& vfs, const Ruleset& ruleset,
                                     assets::EvolutionTable& table) {
  auto catalog = species::SpeciesCatalog::read(vfs);
  if (!catalog) {
    return std::unexpected{catalog.error()};
  }
  if (catalog->species().empty()) {
    return {};
  }
  auto digimon = loadPatchedDigimonTable(vfs, ruleset);
  if (!digimon) {
    return std::unexpected{digimon.error()};
  }
  for (const species::CatalogNote& note : species::applyEdges(*catalog, *digimon, table)) {
    core::logInfo("species: {} left out: {}", note.what, note.why);
  }
  return {};
}

} // namespace dwe::ruleset
