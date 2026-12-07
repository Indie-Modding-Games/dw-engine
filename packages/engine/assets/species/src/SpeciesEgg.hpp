#pragma once

#include <CoreError.hpp>
#include <DigimonTable.hpp>
#include <SpeciesCatalog.hpp>
#include <SpeciesDefinition.hpp>

#include <span>
#include <string>

namespace dwe::species {

// The baby an egg hatches into (apps/docs/modding/species.md, "Eggs"): its one `to:` edge, which
// asks for nothing. An egg comes from no species.
core::Result<std::string> hatchOf(const SpeciesDefinition& egg, std::span<const SpeciesEdge> edges);

// The catalog's eggs whose baby the table has as a level 1 species, in load order.
[[nodiscard]] EggSelection installedEggs(const SpeciesCatalog& catalog,
                                         const assets::DigimonTable& table);

} // namespace dwe::species
