#pragma once

#include <dwe/assets/virtual_file_system.hpp>

#include <cstddef>
#include <string>
#include <vector>

namespace dwe::app {

// A map's NPC slot that names a species the species table lacks: the field skips that spawn.
struct SkippedSpawn {
  std::string map;
  std::size_t slot = 0;
  std::string species;

  friend bool operator==(const SkippedSpawn&, const SkippedSpawn&) = default;
};

// The spawns of the maps a mod adds or patches whose species is not installed (D11), in map order.
// The game's own maps name only the base species, which are essential (essentialSpecies).
[[nodiscard]] std::vector<SkippedSpawn>
modSpawnsWithoutSpecies(const assets::VirtualFileSystem& files);

} // namespace dwe::app
