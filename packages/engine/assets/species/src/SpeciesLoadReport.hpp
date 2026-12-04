#pragma once

#include <CatalogNote.hpp>
#include <SpeciesPacks.hpp>
#include <dwe/assets/virtual_file_system.hpp>

#include <vector>

namespace dwe::species {

// What loading the installed species left out and why (D11): the folders that gave no species,
// the edges two species declare differently, and the edges whose other end the mounted species
// table lacks.
std::vector<CatalogNote> speciesLoadNotes(const SpeciesPacks& packs,
                                          const assets::VirtualFileSystem& files);

} // namespace dwe::species
