#include <InventoryTrade.hpp>

#include <algorithm>
#include <optional>
#include <vector>

namespace dwe::game::inventory {

namespace {

using Slots = std::vector<std::optional<Stack>>;

std::int32_t heldOf(const Slots& slots, assets::ItemHandle item) {
  std::int32_t held = 0;
  for (const std::optional<Stack>& slot : slots) {
    if (slot && slot->item == item) {
      held += slot->count;
    }
  }
  return held;
}

void takeFirstToLast(Slots& slots, const Stack& given) {
  std::int32_t left = given.count;
  for (std::optional<Stack>& slot : slots) {
    if (left == 0) {
      break;
    }
    if (!slot || slot->item != given.item) {
      continue;
    }
    const std::int32_t taken = std::min(left, slot->count);
    slot->count -= taken;
    left -= taken;
    if (slot->count == 0) {
      slot.reset();
    }
  }
}

// canSwap and swapItems on a copy of the usable slots, which holds the result when it fits.
SwapCheck swapOn(const Inventory& inventory, Slots& slots, std::span<const Stack> give,
                 std::span<const Stack> get) {
  for (const Stack& given : give) {
    if (given.count <= 0 || heldOf(slots, given.item) < given.count) {
      return SwapCheck::Missing;
    }
    takeFirstToLast(slots, given);
  }
  for (const Stack& got : get) {
    if (got.count <= 0) {
      return SwapCheck::NoRoom;
    }
    if (inventory.addTo(slots, got.item, got.count).added != got.count) {
      return SwapCheck::NoRoom;
    }
  }
  return SwapCheck::Ok;
}

} // namespace

SwapCheck canSwap(const Inventory& inventory, std::span<const Stack> give,
                  std::span<const Stack> get) {
  Slots trial{inventory.slots().begin(), inventory.slots().end()};
  return swapOn(inventory, trial, give, get);
}

SwapCheck swapItems(Inventory& inventory, std::span<const Stack> give, std::span<const Stack> get) {
  Slots trial{inventory.slots().begin(), inventory.slots().end()};
  const SwapCheck check = swapOn(inventory, trial, give, get);
  if (check == SwapCheck::Ok) {
    inventory.rearrange(trial);
  }
  return check;
}

} // namespace dwe::game::inventory
