#pragma once

#include <MapDocument.hpp>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <optional>
#include <utility>
#include <vector>

namespace dwe::game::field {

// The first free slot of a list that may hold `limit`, growing it up to the limit.
template <typename T>
std::optional<std::size_t> freeSlot(std::vector<std::optional<T>>& slots, std::int32_t limit) {
  const auto found =
      std::ranges::find_if(slots, [](const std::optional<T>& slot) { return !slot.has_value(); });
  if (found != slots.end()) {
    return static_cast<std::size_t>(found - slots.begin());
  }
  if (std::cmp_greater_equal(slots.size(), std::max(limit, 0))) {
    return std::nullopt;
  }
  slots.emplace_back();
  return slots.size() - 1;
}

// Whether a cell is within `cells` of the player's on each axis.
inline bool inReach(std::int32_t cells, assets::CollisionCell player, assets::CollisionCell item) {
  return std::abs(player.column - item.column) <= cells && std::abs(player.row - item.row) <= cells;
}

} // namespace dwe::game::field
