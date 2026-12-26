#pragma once

#include <DigimonTable.hpp>
#include <LoadReport.hpp>
#include <MapDocument.hpp>

#include <cstddef>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace dwe::app {

// A map's NPC slot that names a species the species table lacks: the field skips that spawn.
struct SkippedSpawn {
  std::string map;
  std::size_t slot = 0;
  std::string species;

  friend bool operator==(const SkippedSpawn&, const SkippedSpawn&) = default;
};

// The spawns of one map whose species is not installed (D11), in slot order. The game checks each
// map as it is entered; `dwx validate` checks every map of a pack.
[[nodiscard]] std::vector<SkippedSpawn> spawnsWithoutSpecies(std::string_view map,
                                                             std::span<const assets::MapNpc> npcs,
                                                             const assets::DigimonTable& table);

void reportSkippedSpawns(std::span<const SkippedSpawn> spawns, modules::LoadReport& report);

} // namespace dwe::app
