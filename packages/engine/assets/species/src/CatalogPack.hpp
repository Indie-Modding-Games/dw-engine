#pragma once

#include <SpeciesCatalog.hpp>
#include <dwe/core/error.hpp>

#include <map>
#include <string>
#include <string_view>

namespace dwe::species {

// The pack that serves the disc species' rows to the systems that read the typed tables
// (data/digimon, data/raise, data/evolution, data/evolution_chart) and their names
// (text/<lang>/species.yaml), made from their folders. It stacks right over the base pack.
inline constexpr std::string_view CatalogPackId = "species";

// A pack's files by path, as text.
using CatalogPackFiles = std::map<std::string, std::string, std::less<>>;

// The pack's files for the catalog's disc species; none when it has no disc species.
core::Result<CatalogPackFiles> catalogPackFiles(const SpeciesCatalog& catalog);

// The text key of a species' name (`species.digimon_names.agum`, `author.digimon_names.name`).
[[nodiscard]] std::string speciesNameKey(std::string_view contentId);

} // namespace dwe::species
