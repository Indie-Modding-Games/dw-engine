#pragma once

// A row of NPCs on a test map, and the roster of a co-op host and two guests.

#include <dwe/assets/map_document.hpp>
#include <dwe/game/field/npcs.hpp>

#include <doctest/doctest.h>

#include <cstddef>
#include <cstdint>
#include <string>
#include <utility>
#include <vector>

#include "coop/world/CoopWorld.hpp"

namespace dwe::app::test {

// `count` NPC records of `typeId` in a row, 400 apart, their scripts numbered from `firstScript`.
inline std::vector<assets::MapNpc> npcRow(std::size_t count, std::int32_t typeId,
                                          std::int32_t firstScript) {
  std::vector<assets::MapNpc> records(count);
  for (std::size_t slot = 0; slot < records.size(); ++slot) {
    records[slot].typeId = typeId;
    records[slot].scriptId = static_cast<std::int32_t>(slot) + firstScript;
    records[slot].position = {static_cast<std::int32_t>(slot) * 400, 0, 0};
  }
  return records;
}

// The NPCs enter the records' map and spawn every one of them as `species`.
inline void spawnRow(game::field::FieldNpcs& npcs, const std::vector<assets::MapNpc>& records,
                     std::int32_t species) {
  npcs.enterMap(records);
  for (std::size_t slot = 0; slot < records.size(); ++slot) {
    REQUIRE(npcs.spawn(
        {.slot = slot, .species = species, .autotalk = true, .model = "npc", .radius = 100.0F}));
  }
}

// The host on `hostMap`, guest 1 on "cave", leading it when `oneLeads`, and guest 2 on `twoMap`.
inline game::coop::Roster rosterOfThree(std::uint32_t revision, std::string hostMap, bool oneLeads,
                                        std::string twoMap) {
  return {.revision = revision,
          .players = {{.id = 0, .name = "Host", .partnerSpecies = {}, .mapId = std::move(hostMap)},
                      {.id = 1,
                       .name = "One",
                       .partnerSpecies = {},
                       .mapId = "cave",
                       .fighting = false,
                       .lead = oneLeads},
                      {.id = 2, .name = "Two", .partnerSpecies = {}, .mapId = std::move(twoMap)}}};
}

} // namespace dwe::app::test
