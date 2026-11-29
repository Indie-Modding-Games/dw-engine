#pragma once

#include <dwe/game/partner/poop_piles.hpp>

#include <cstdint>
#include <string>
#include <vector>

namespace dwe::app {

// A guest's poop piles go through the host (multiplayer.md "Shared world interactions"); an eat
// or a scoop (the poop cleanup) waits for the host's word so a pile is never taken twice.
struct FieldPileShare {
  struct Eat {
    enum class State : std::uint8_t { None, Asked, Sent, Granted, Refused };

    State state = State::None;
    std::string mapId;
    game::partner::Tile tile;
    // The ask's number as sent, to match the host's answer.
    std::uint32_t number = 0;
    // Granted: the pile's size on the host.
    std::int32_t size = 0;
  };

  std::vector<game::partner::PoopPile> left;
  Eat eat;
  Eat scoop;
};

} // namespace dwe::app
