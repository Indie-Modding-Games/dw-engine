#pragma once

#include <dwe/assets/evolution_table.hpp>
#include <dwe/assets/virtual_file_system.hpp>
#include <dwe/core/error.hpp>
#include <dwe/ruleset/ruleset.hpp>

namespace dwe::ruleset {

// The installed species' edges and reference stats over a ruleset's patched evolution table (D10,
// species::applyEdges): an edge whose other end the patched species table lacks is left out.
core::Result<void> addInstalledEdges(const assets::VirtualFileSystem& vfs, const Ruleset& ruleset,
                                     assets::EvolutionTable& table);

} // namespace dwe::ruleset
