#pragma once

#include <dwe/game/coop/protocol.hpp>

#include <doctest/doctest.h>

#include <array>
#include <cstddef>
#include <memory>
#include <vector>

#include "coop/bridge/CoopGameplayBridge.hpp"
#include "packages/game/coop/tests/support/coop_room.hpp"

namespace dwe::app::test {

// The links of the room: one simulated network and one bridge on each side per guest.
struct CoopRoamLinks {
  static constexpr std::size_t Guests = 2;

  game::coop::test::CoopRoom room{{.guests = Guests}};
  std::array<NetworkFieldController, Guests * 2> controllers;
  std::vector<std::unique_ptr<CoopGameplayBridge>> hostSides;
  std::vector<std::unique_ptr<CoopGameplayBridge>> guestSides;

  CoopRoamLinks() {
    REQUIRE(room.connect());
    for (std::size_t index = 0; index < Guests; ++index) {
      const auto id = static_cast<game::coop::PlayerId>(index + 1);
      hostSides.push_back(
          std::make_unique<CoopGameplayBridge>(room.host(id), controllers[index * 2]));
      guestSides.push_back(
          std::make_unique<CoopGameplayBridge>(room.guest(id), controllers[(index * 2) + 1]));
    }
  }
};

} // namespace dwe::app::test
