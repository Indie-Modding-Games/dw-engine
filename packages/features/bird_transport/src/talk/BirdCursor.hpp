#pragma once

#include <cstdint>

namespace dwe::features::bird_transport {

// The transport menu's cursor (ItemMenuBox of tickBirdraTransport): six rows that never scroll;
// the cursor stops at the ends (itemMenuCursorUp and itemMenuCursorDown). R1 (walk) held makes
// up and down jump to the ends (itemMenuCursorTop, itemMenuCursorBottom).
struct BirdCursor {
  std::int32_t row = 0;
  bool jumpHeld = false;

  void up() { row = row > 0 ? row - 1 : 0; }
  void down(std::int32_t count) { row = row + 1 < count ? row + 1 : row; }

  void move(bool upward, std::int32_t count) {
    if (!jumpHeld) {
      upward ? up() : down(count);
    } else {
      row = upward || count == 0 ? 0 : count - 1;
    }
  }
};

} // namespace dwe::features::bird_transport
