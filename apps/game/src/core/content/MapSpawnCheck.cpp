#include "MapSpawnCheck.hpp"

#include <format>

namespace dwe::app {

std::vector<SkippedSpawn> spawnsWithoutSpecies(std::string_view map,
                                               std::span<const assets::MapNpc> npcs,
                                               const assets::DigimonTable& table) {
  std::vector<SkippedSpawn> skipped;
  for (std::size_t slot = 0; slot < npcs.size(); ++slot) {
    const auto& species = npcs[slot].digimon;
    if (species && table.find(*species) == nullptr) {
      skipped.push_back({.map = std::string{map}, .slot = slot, .species = *species});
    }
  }
  return skipped;
}

void reportSkippedSpawns(std::span<const SkippedSpawn> spawns, modules::LoadReport& report) {
  for (const SkippedSpawn& spawn : spawns) {
    report.add(modules::Reference::MapSpawn, std::format("map {} slot {}", spawn.map, spawn.slot),
               std::format("species {} is not installed", spawn.species));
  }
}

} // namespace dwe::app
