#pragma once

#include <CurlingTypes.hpp>

#include <cstddef>
#include <cstdint>

namespace dwe::game::curling {

// The turn's registers KAR_tickMatchState keeps in the overlay's globals.
struct TurnState {
  std::int32_t state = 0;    // MAIN_D_80135244
  std::int32_t selected = 0; // MAIN_D_8013523A
  std::int32_t team = 0;     // MAIN_D_8013523C
  std::int32_t power = 0;    // MAIN_D_8013523E
  std::int32_t aim = 0;      // MAIN_D_8013524C
  // MAIN_D_80135252: the intro counter (stone i of a rack shows from i*60+60), the opponent's
  // step timer and the comment's hint group.
  std::int32_t counter = 0;
  std::int32_t turnStep = 0; // MAIN_D_80135254
  std::int32_t blink = 0;    // MAIN_D_80135220

  [[nodiscard]] Phase phase() const { return static_cast<Phase>(state); }
  [[nodiscard]] bool is(Phase at) const { return state == static_cast<std::int32_t>(at); }
  void go(Phase to) { state = static_cast<std::int32_t>(to); }
  // Who throws as the animations and the facings count: 0 the player, 1 the opponent.
  [[nodiscard]] std::int32_t thrower() const { return team != 0 ? 1 : 0; }
  [[nodiscard]] StoneRef stone() const {
    return {.team = static_cast<std::size_t>(team), .index = static_cast<std::size_t>(selected)};
  }
  // Whether "Ready" shows this frame (KAR_renderReadyPrompt).
  [[nodiscard]] bool readyShown() const { return is(Phase::Ready) && (blink & 8) != 0; }
};

} // namespace dwe::game::curling
