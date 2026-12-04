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

#include "CoopOutgoingSupport.hpp"
#include "coop/world/CoopWorld.hpp"
#include "death/death/DeathScene.hpp"
#include "packages/game/field/tests/fixture.hpp"

namespace dwe::app::test::coop_world {

namespace coop = dwe::game::coop;
using dwe::app::test::messagesOf;
using dwe::app::test::onlyMessageOf;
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

// A host on "room" with guest 1 joined and standing in its field, not placed yet.
struct JoinedHost {
  dwe::scene::World world;
  Field field{world, originalRules()};
  CoopHostWorld host{"Host", "agumon"};

  JoinedHost() {
    field.enterMapAt(roomMap("room"), at(0.0F, 0.0F));
    REQUIRE(host.join("Guest", "gabumon", Millis{0}) == coop::GuestPlayerId);
    REQUIRE(field.addPlayer(coop::GuestPlayerId, at(500.0F, 0.0F)));
  }
};

// The host with guest 1 placed (its first correction taken).
struct HostSession : JoinedHost {
  std::uint32_t serial = 1;
  coop::PlayerCorrection placed;

  HostSession() {
    const auto out = host.tick(field, serial, std::nullopt, Millis{0});
    placed = onlyMessageOf<coop::PlayerCorrection>(out, coop::GuestPlayerId);
  }

  // The host's move to "next", by its exit 2, as its next tick tells the guests.
  std::vector<CoopOutgoing> hostToNext() {
    field.enterMapAt(roomMap("next"), at(-300.0F, 0.0F));
    return host.tick(field, serial + 1, 2, Millis{100});
  }

  // A second guest, at (-500, 0), as the host's next tick places it.
  std::vector<CoopOutgoing> seatSecond(coop::PlayerId second) {
    REQUIRE(host.join("Other", "patamon", Millis{0}) == second);
    REQUIRE(field.addPlayer(second, at(-500.0F, 0.0F)));
    return host.tick(field, serial, std::nullopt, Millis{10});
  }

  // The guest's state `sequence` of `epoch` at (x, z) on `map`, as the host hears it at `now`.
  void hear(std::uint32_t sequence, std::uint16_t epoch, std::int32_t x, std::int32_t z, Millis now,
            std::string map = "room") {
    host.receive(coop::GuestPlayerId,
                 stateOf(coop::GuestPlayerId, sequence, epoch, x, z, std::move(map)), now);
  }
};

// A guest on its own field in "room".
struct GuestField {
  dwe::scene::World world;
  Field field{world, originalRules()};
  CoopGuestWorld guest{coop::GuestPlayerId};

  GuestField() { field.enterMapAt(roomMap("room"), at(0.0F, 0.0F)); }
};

// The guest placed by the host's first correction at the origin.
struct PlacedGuest : GuestField {
  PlacedGuest() {
    guest.receive(coop::PlayerCorrection{.player = coop::GuestPlayerId,
                                         .epoch = 1,
                                         .mapId = "room",
                                         .exit = std::nullopt,
                                         .x = 0,
                                         .y = 0,
                                         .z = 0,
                                         .yaw = 0});
    CHECK_FALSE(guest.apply(field, false));
  }
};

} // namespace dwe::app::test::coop_world
