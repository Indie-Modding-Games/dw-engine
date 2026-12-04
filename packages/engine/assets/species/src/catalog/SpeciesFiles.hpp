#pragma once

#include <SpeciesId.hpp>
#include <dwe/assets/virtual_file_system.hpp>
#include <dwe/core/error.hpp>

#include <cstddef>
#include <map>
#include <optional>
#include <span>
#include <string>
#include <vector>

namespace dwe::species {

// The data files of one species folder in the mounted packs: species.yaml, evolution.yaml,
// chart.yaml and animations.yaml by leaf (`species`), its texts by language. A translation pack
// may give a disc species' text/<lang>.yaml, the game pack its animations.yaml: each file wins as
// any asset does.
struct SpeciesFileSet {
  SpeciesId id;
  // The place in the stack of the pack that gives its species.yaml.
  std::size_t pack = 0;
  std::map<std::string, assets::AssetId, std::less<>> files{};
  std::map<std::string, assets::AssetId, std::less<>> texts{};
};

// The species folders of the mounted packs that have a species.yaml, in the order of the packs
// that give it. A disc species (`digimon/<name>/`) counts only from the engine's own packs.
[[nodiscard]] std::vector<SpeciesFileSet> findSpeciesFiles(const assets::VirtualFileSystem& files);

// Reads one of a species' files as text; nothing when it has none.
core::Result<std::optional<std::string>> readSpeciesFile(const assets::VirtualFileSystem& files,
                                                         const SpeciesFileSet& set,
                                                         std::string_view leaf);

// A hash of the bytes of every data file of these species, ids and paths included: two catalogs
// with the same hash read the same.
core::Result<std::string> hashSpeciesFiles(const assets::VirtualFileSystem& files,
                                           std::span<const SpeciesFileSet> species);

} // namespace dwe::species
