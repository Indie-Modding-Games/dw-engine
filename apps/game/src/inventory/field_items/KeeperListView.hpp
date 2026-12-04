#pragma once

#include <cstdint>
#include <optional>

namespace dwe::app {

// One of the keeper's two lists as the window shows it (ItemMenuBox): the first row shown and the
// cursor's row among the shown ones.
struct KeeperListView {
  std::int32_t top = 0;
  std::int32_t cursor = 0;

  [[nodiscard]] std::int32_t index() const { return top + cursor; }
  // itemMenuCursorUp and itemMenuCursorDown: the cursor stops at the ends; the list scrolls under
  // it at the window's edges. False when it does not move.
  bool up();
  bool down(std::int32_t count);
  // itemMenuCursorMoveToTop and itemMenuCursorMoveToBottom.
  void toTop();
  void toBottom(std::int32_t count);
  // keeperScrollLeftToItem and keeperScrollRightToItem: shows the row `found` (or, when the item
  // is gone, keeps the cursor in the shorter list).
  void scrollTo(std::optional<std::int32_t> found, std::int32_t count, bool keepInList);
};

inline constexpr std::int32_t KeeperVisibleRows = 5;

} // namespace dwe::app
