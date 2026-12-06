#pragma once

#include <ItemMenuCursor.hpp>

#include <cstdint>

namespace dwe::features::bird_transport {

// The transport menu's cursor (ItemMenuBox of tickBirdraTransport): six rows that never scroll;
// the cursor stops at the ends (itemMenuCursorUp and itemMenuCursorDown). R1 (walk) held makes
// up and down jump to the ends (itemMenuCursorTop, itemMenuCursorBottom).
struct BirdCursor : screens::ItemMenuCursor {
  bool jumpHeld = false;

  void move(bool upward, std::int32_t count) {
    if (!jumpHeld) {
      upward ? up() : down(count);
    } else {
      row = upward || count == 0 ? 0 : count - 1;
    }
  }
};

} // namespace dwe::features::bird_transport
