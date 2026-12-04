#pragma once

#include <dwe/assets/OriginalSpeciesTables.hpp>
#include <dwe/assets/SpeciesFiles.hpp>
#include <dwe/assets/virtual_file_system.hpp>
#include <dwe/core/error.hpp>

#include <map>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace dwe::assets {

// The pack that serves the disc species' rows to the systems that read the typed tables
// (data/digimon, data/raise, data/evolution, data/evolution_chart) and their names
// (text/<lang>/species.yaml), made from their folders (D10). It stacks right over the base pack.
inline constexpr std::string_view SpeciesTablesPackId = "species";

// A pack's files by path, as text.
using PackFileTexts = std::map<std::string, std::string, std::less<>>;

// The disc species of these folders, read: their files and their names by language.
core::Result<std::vector<OriginalSpecies>>
readOriginalSpecies(const VirtualFileSystem& files, std::span<const SpeciesFileSet> folders);

// The pack's files for these disc species; none when there are none.
core::Result<PackFileTexts> speciesTablesPackFiles(std::span<const OriginalSpecies> species);

// The text key of a species' name (`species.digimon_names.agum`, `author.digimon_names.name`).
[[nodiscard]] std::string speciesNameKey(std::string_view contentId);

} // namespace dwe::assets
