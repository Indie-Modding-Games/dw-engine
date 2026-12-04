#pragma once

#include <CatalogNote.hpp>
#include <SpeciesCatalog.hpp>
#include <dwe/assets/digimon_table.hpp>
#include <dwe/assets/evolution_table.hpp>

#include <vector>

namespace dwe::species {

// Puts the catalog into an evolution table while the central tables last (A4): each installed
// species' reference stats, and each edge whose two ends the species table has, as a target of
// its source's path (after the targets it had, higher priority first) and a source of its target's.
// An edge into an installed species also gives that species its requirement row. The edges left
// out come back as notes.
std::vector<CatalogNote> applyEdges(const SpeciesCatalog& catalog,
                                    const assets::DigimonTable& installed,
                                    assets::EvolutionTable& table);

} // namespace dwe::species
