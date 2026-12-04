#pragma once

// The co-op game's shared world on each side (#353 authority, #354 transforms, #355 lifecycle,
// #356 maps, #358 smoothing), against bare fields: what the tests in this folder share.

#include <dwe/game/coop/battle.hpp>
#include <dwe/game/field/field.hpp>
#include <dwe/scene/world.hpp>

#include <doctest/doctest.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <memory>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "coop/world/CoopWorld.hpp"
#include "death/death/DeathScene.hpp"
#include "packages/game/field/tests/fixture.hpp"

namespace dwe::app::test::coop_world {

namespace coop = dwe::game::coop;
using dwe::game::field::Field;
using dwe::game::field::testing::originalRules;
using dwe::game::field::testing::roomMap;
using dwe::net::Millis;

inline dwe::assets::SpawnPoint at(float x, float z) {
  return {.position = {x, 0.0F, z}, .yaw = 0.0F};
}

inline coop::PlayerState stateOf(coop::PlayerId id, std::uint32_t sequence, std::uint16_t epoch,
                                 std::int32_t x, std::int32_t z, std::string map = "room") {
  return {.player = id,
          .sequence = sequence,
          .epoch = epoch,
          .mapId = std::move(map),
          .x = x,
          .y = 0,
          .z = z,
          .yaw = 0,
          .motion = coop::Motion::Run};
}

template <typename T>
std::vector<T> messagesOf(const std::vector<CoopOutgoing>& out, coop::PlayerId to) {
  std::vector<T> found;
  for (const CoopOutgoing& message : out) {
    if (message.to == to) {
      if (const auto* typed = std::get_if<T>(&message.message)) {
        found.push_back(*typed);
      }
    }
  }
  return found;
}

// A host on "room" with guest 1 in its field, joined and placed (its first correction taken).
struct HostSession {
  dwe::scene::World world;
  Field field{world, originalRules()};
  CoopHostWorld host{"Host", "agumon"};
  std::uint32_t serial = 1;
  coop::PlayerCorrection placed;

  HostSession() {
    field.enterMapAt(roomMap("room"), at(0.0F, 0.0F));
    REQUIRE(host.join("Guest", "gabumon", Millis{0}) == coop::GuestPlayerId);
    REQUIRE(field.addPlayer(coop::GuestPlayerId, at(500.0F, 0.0F)));
    const auto out = host.tick(field, serial, std::nullopt, Millis{0});
    const auto corrections = messagesOf<coop::PlayerCorrection>(out, coop::GuestPlayerId);
    REQUIRE(corrections.size() == 1);
    placed = corrections.front();
  }
};

} // namespace dwe::app::test::coop_world
