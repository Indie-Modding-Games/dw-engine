#include "KeeperListView.hpp"

#include <algorithm>

namespace dwe::app {

bool KeeperListView::up() {
  if (index() == 0) {
    return false;
  }
  if (cursor == 0) {
    --top;
  } else {
    --cursor;
  }
  return true;
}

bool KeeperListView::down(std::int32_t count) {
  if (index() + 1 >= count) {
    return false;
  }
  if (cursor + 1 == KeeperVisibleRows) {
    ++top;
  } else {
    ++cursor;
  }
  return true;
}

void KeeperListView::toTop() {
  top = 0;
  cursor = 0;
}

void KeeperListView::toBottom(std::int32_t count) {
  const std::int32_t past = count - KeeperVisibleRows;
  if (past <= 0) {
    top = 0;
    cursor = std::max(count - 1, 0);
  } else {
    top = past;
    cursor = KeeperVisibleRows - 1;
  }
}

void KeeperListView::scrollTo(std::optional<std::int32_t> found, std::int32_t count,
                              bool keepInList) {
  std::int32_t row = 0;
  if (found) {
    row = *found;
  } else {
    if (!keepInList) {
      return;
    }
    // keeperScrollLeftToItem: the item left the keeper's list.
    if (count == 0) {
      toTop();
      return;
    }
    row = std::min(index(), count - 1);
    if (top + KeeperVisibleRows >= count && top != 0) {
      --top;
      return;
    }
  }
  if (row >= top && row < top + KeeperVisibleRows) {
    cursor = row - top;
    return;
  }
  const std::int32_t past = row - KeeperVisibleRows;
  if (past < 0) {
    top = 0;
    cursor = row;
  } else {
    top = past + 1;
    cursor = KeeperVisibleRows - 1;
  }
}

} // namespace dwe::app
