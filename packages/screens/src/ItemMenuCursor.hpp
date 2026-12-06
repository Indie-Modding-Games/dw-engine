#pragma once

#include <cstdint>

namespace dwe::screens {

// The cursor of an item menu box whose rows do not scroll: it stops at the ends
// (itemMenuCursorUp and itemMenuCursorDown).
struct ItemMenuCursor {
  std::int32_t row = 0;

  void up() { row = row > 0 ? row - 1 : 0; }
  void down(std::int32_t count) { row = row + 1 < count ? row + 1 : row; }
};

} // namespace dwe::screens
