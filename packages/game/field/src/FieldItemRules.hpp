#pragma once

#include <cstdint>

namespace dwe::game::field {

struct FieldItemRules {
  // How many items the ground and the chests hold at once; a spawn past them is lost.
  std::int32_t groundSlots = 0;
  std::int32_t chestSlots = 0;
  // An item or a chest is in reach of the player within this many cells, on each axis.
  std::int32_t reachCells = 0;
};

} // namespace dwe::game::field
