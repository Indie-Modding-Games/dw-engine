#pragma once

#include <AssetId.hpp>
#include <SpeciesPacks.hpp>
#include <VirtualFileSystem.hpp>

#include <array>
#include <format>
#include <memory>
#include <string>
#include <string_view>

#include "SpeciesFixture.hpp"

namespace dwe::species::test {

// A text asset of the mounted files, or "" when there is none.
inline std::string textAsset(const assets::VirtualFileSystem& files, std::string_view id) {
  auto bytes = files.read(*assets::AssetId::parse(id));
  return bytes ? std::string{reinterpret_cast<const char*>(bytes->data()), bytes->size()} : "";
}

// A made-up row of data/digimon, in flow style.
inline std::string baseRow(std::string_view id, int index, int level) {
  std::string moves;
  for (int slot = 0; slot < 16; ++slot) {
    moves += slot == 0 ? "null" : ", null";
  }
  return std::format("- {{id: \"{0}\", index: {1}, name: \"Made-up {0}\", file_name: null, "
                     "bone_count: 1, radius: 100, height: 200, type: 0, level: {2}, "
                     "special: [null, null, null], drop_item: null, drop_chance: 0, "
                     "moves: [{3}]}}\n",
                     id, index, level, moves);
}

inline std::string manifest(std::string_view id) {
  return std::format("id: {}\nversion: 0.1.0\nlayer: base\napi: \"1.4\"\n", id);
}

// Made-up base and game packs in memory with two species, species_a (a rookie) and species_b, and
// the species installed in a folder on top.
struct SpeciesMount {
  explicit SpeciesMount(const test_support::TempFolder& folder)
      : packs(std::make_unique<SpeciesPacks>(folder.path())) {
    memory.addFile("base/pack.yaml", manifest("base"));
    memory.addFile("base/data/digimon.yaml",
                   "digimon:\n" + baseRow("species_a", 0, 3) + baseRow("species_b", 1, 4));
    memory.addFile("game/pack.yaml",
                   manifest("game") + "dependencies:\n  - id: base\n    min_version: 0.1.0\n");
    std::vector<assets::PackLocation> locations{
        {.fileSystem = &memory, .root = "base", .origin = assets::PackOrigin::Engine},
        {.fileSystem = &memory, .root = "game", .origin = assets::PackOrigin::Engine}};
    for (const std::filesystem::path& root : packs->packRoots()) {
      locations.push_back({.fileSystem = &packs->files(), .root = root});
    }
    auto mounted = assets::VirtualFileSystem::mount(locations);
    if (!mounted) {
      error = mounted.error().message;
      return;
    }
    files = std::make_unique<assets::VirtualFileSystem>(std::move(*mounted));
  }

  assets::MemoryFileSystem memory;
  std::unique_ptr<SpeciesPacks> packs;
  std::unique_ptr<assets::VirtualFileSystem> files;
  std::string error;
};

} // namespace dwe::species::test
