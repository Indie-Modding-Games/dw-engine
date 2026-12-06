#pragma once

#include <cstdint>
#include <string_view>

#include "inventory/bag/DiscardScreen.hpp"

namespace dwe::app {

// Moves a shop list's cursor for an "up" or "down" action (itemMenuCursorUp and
// itemMenuCursorDown), to the first or last row while the jump button is held. False for any other
// action.
inline bool moveShopList(DiscardListView& list, std::string_view action, bool jump,
                         std::int32_t count) {
  if (action == "up") {
    jump ? list.toTop() : list.up();
    return true;
  }
  if (action == "down") {
    jump ? list.toBottom(count) : list.down(count);
    return true;
  }
  return false;
}

} // namespace dwe::app
