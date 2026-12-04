#pragma once

#include <dwe/assets/asset_id.hpp>
#include <dwe/assets/virtual_file_system.hpp>
#include <dwe/core/error.hpp>

#include <cstddef>
#include <map>
#include <optional>
#include <span>
#include <string>
#include <vector>

namespace dwe::assets {

// The data files of one species folder in the mounted packs (D10): species.yaml, evolution.yaml,
// chart.yaml and animations.yaml by leaf (`species`), its texts by language. A translation pack
// may give a disc species' text/<lang>.yaml, the game pack its animations.yaml: each file wins as
// any asset does.
struct SpeciesFileSet {
  // The folder's id: `author.name`, or `name` for a disc species.
  std::string folder;
  // A disc species: a folder `digimon/<name>/` of the engine's own packs.
  bool original = false;
  // The place in the stack of the pack that gives its species.yaml.
  std::size_t pack = 0;
  std::map<std::string, AssetId, std::less<>> files{};
  std::map<std::string, AssetId, std::less<>> texts{};
};

// The species folders of the mounted packs that have a species.yaml, in the order of the packs
// that give it. A disc species counts only from the engine's own packs.
[[nodiscard]] std::vector<SpeciesFileSet> findSpeciesFiles(const VirtualFileSystem& files);

// Reads one of a species' files as text; nothing when it has none.
core::Result<std::optional<std::string>>
readSpeciesFile(const VirtualFileSystem& files, const SpeciesFileSet& set, std::string_view leaf);

// A hash of the bytes of every data file of these species, paths included: two catalogs with the
// same hash read the same.
core::Result<std::string> hashSpeciesFiles(const VirtualFileSystem& files,
                                           std::span<const SpeciesFileSet> species);

} // namespace dwe::assets
