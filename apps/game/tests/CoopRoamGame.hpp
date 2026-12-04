#pragma once

#include <dwe/game/field/field.hpp>
#include <dwe/game/partner/care_rules.hpp>
#include <dwe/game/partner/poop_piles.hpp>
#include <dwe/game/story/story_state.hpp>
#include <dwe/ruleset/random.hpp>
#include <dwe/scene/world.hpp>

#include <doctest/doctest.h>

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>

#include "coop/roam/CoopNpcMirror.hpp"
#include "coop/world/CoopWorldState.hpp"
#include "packages/game/field/tests/fixture.hpp"

namespace dwe::app::test {

// A map of the test world: the field fixture's room with two NPCs that walk between waypoints.
inline assets::MapDocument roamMap(std::string id) {
  assets::MapDocument map = game::field::testing::roomMap(std::move(id));
  for (const std::int32_t x : {800, -800}) {
    assets::MapNpc npc;
    npc.typeId = 1;
    npc.position = {x, 0, 0};
    npc.scriptId = static_cast<std::int32_t>(map.npcs.size()) + 5;
    npc.hp = 10;
    npc.currentHp = 10;
    npc.aiSections = {1, 0, 1, 1, -1, -1, -1, -1};
    npc.waypoints = {{x, 0, -1500}, {0, 0, 0}};
    map.npcs.push_back(npc);
  }
  return map;
}

// The map's two NPCs on the field, as its map head spawns them.
inline void spawnRoamNpcs(game::field::Field& field) {
  for (std::size_t slot = 0; slot < 2; ++slot) {
    REQUIRE(field.npcs().spawn(
        {.slot = slot, .species = 1, .autotalk = false, .model = "npc", .radius = 100.0F}));
  }
}

inline game::partner::ToiletRules roamToilet() {
  game::partner::ToiletRules rules;
  rules.pilesPerMap = 16;
  rules.pilesTotal = 100;
  return rules;
}

// One windowless game of the room: its field, its story, its piles and its NPC mirror, as a
// PlaySession holds them.
struct CoopRoamGame {
  scene::World world;
  game::field::Field field{world, game::field::testing::originalRules()};
  game::story::StoryState story;
  game::partner::PoopPiles piles{roamToilet()};
  ruleset::Random random{7};
  FieldPileShare pileShare;
  CoopNpcMirror mirror;
  std::uint32_t serial = 0;

  CoopRoamGame() { enter("room", {.position = {0.0F, 0.0F, 1500.0F}, .yaw = 0.0F}); }

  void enter(const std::string& mapId, assets::SpawnPoint at) {
    field.enterMapAt(roamMap(mapId), at);
    spawnRoamNpcs(field);
    ++serial;
  }

  [[nodiscard]] CoopWorldView view(bool guest) {
    return {.story = &story,
            .items = nullptr,
            .npcs = &field.npcs(),
            .itemTable = nullptr,
            .mapId = field.mapId(),
            .mapSerial = serial,
            .settled = !field.mapChangePending(),
            .mapEdits = {},
            .shared = {},
            .claim = nullptr,
            .piles = &piles,
            .random = &random,
            .pileShare = guest ? &pileShare : nullptr};
  }

  [[nodiscard]] std::optional<game::field::NpcPose> npc(std::size_t slot) const {
    for (const game::field::NpcPose& pose : field.npcs().poses()) {
      if (pose.slot == slot) {
        return pose;
      }
    }
    return std::nullopt;
  }
};

} // namespace dwe::app::test
