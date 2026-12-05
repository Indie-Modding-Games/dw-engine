#include <InventoryBagMenu.hpp>

#include <algorithm>
#include <array>
#include <optional>
#include <span>
#include <string>
#include <utility>
#include <vector>

#include "messages.hpp"

namespace dwe::game::inventory {

namespace {

// The items of each category by number; items outside the six categories are left where the swaps
// put them. The items a pack adds have numbers after the original's, so they go after them.
std::vector<assets::ItemHandle> sortedItems(const Inventory& inventory, std::size_t mode,
                                            const assets::ItemTable& items) {
  std::array<std::vector<const assets::ItemEntry*>, SortCategoryCount> categories;
  for (const std::optional<Stack>& slot : inventory.slots()) {
    if (!slot) {
      continue;
    }
    const assets::ItemEntry& entry = items.at(slot->item);
    if (entry.sortingValue >= 0 && std::cmp_less(entry.sortingValue, SortCategoryCount)) {
      categories.at(static_cast<std::size_t>(entry.sortingValue)).push_back(&entry);
    }
  }
  std::vector<assets::ItemHandle> desired;
  for (const std::int32_t category : inventory.rules().sortOrders[mode]) {
    std::vector<const assets::ItemEntry*>& members =
        categories.at(static_cast<std::size_t>(category));
    std::ranges::sort(members, {}, &assets::ItemEntry::index);
    for (const assets::ItemEntry* member : members) {
      desired.push_back(items.handleOf(*member));
    }
  }
  return desired;
}

// inventory.c: sortItems swaps each wanted item into place from the first slot that holds it.
void swapIntoPlace(std::span<std::optional<Stack>> usable,
                   const std::vector<assets::ItemHandle>& desired) {
  for (std::size_t i = 0; i < desired.size(); ++i) {
    const std::optional<Stack>& current = usable[i];
    if (current.has_value() && current->item == desired[i]) {
      continue;
    }
    const auto holder = std::ranges::find_if(usable, [&](const std::optional<Stack>& slot) {
      return slot.has_value() && slot->item == desired[i];
    });
    std::swap(usable[i], *holder);
  }
}

} // namespace

core::Result<void> moveSlot(Inventory& inventory, std::size_t from, std::size_t to) {
  const std::size_t size = inventory.slots().size();
  for (const std::size_t slot : {from, to}) {
    if (slot >= size) {
      return core::fail(messages::formatMessage(messages::SlotOutOfRange, slot, size));
    }
  }
  // inventory.c: moveItem swaps the item, its count and its name between the two slots.
  std::vector<std::optional<Stack>> moved{inventory.slots().begin(), inventory.slots().end()};
  std::swap(moved[from], moved[to]);
  inventory.rearrange(moved);
  return {};
}

core::Result<void> discardSlot(Inventory& inventory, std::size_t slot,
                               const assets::ItemTable& items, UseContext context) {
  const std::size_t size = inventory.slots().size();
  if (slot >= size) {
    return core::fail(messages::formatMessage(messages::SlotOutOfRange, slot, size));
  }
  if (context != UseContext::Field) {
    return core::fail(std::string{messages::DiscardOnlyInField});
  }
  const std::optional<Stack> stack = inventory.slots()[slot];
  if (!stack) {
    return core::fail(messages::formatMessage(messages::EmptySlot, slot));
  }
  const assets::ItemEntry& entry = items.at(stack->item);
  if (entry.droppable != inventory.rules().use.discardDroppable) {
    return core::fail(messages::formatMessage(messages::NotDiscardable, entry.id));
  }
  // inventory.c: selectDropItem's yes (tickInventoryUI, case 7) calls removeItem with the slot's
  // item and count: the slot empties and every other stack of the item loses as many.
  inventory.remove(stack->item, stack->count);
  return {};
}

core::Result<void> sortBag(Inventory& inventory, std::size_t mode, const assets::ItemTable& items) {
  const std::size_t orders = inventory.rules().sortOrders.size();
  if (mode >= orders) {
    return core::fail(messages::formatMessage(messages::UnknownSortMode, mode, orders));
  }
  std::vector<std::optional<Stack>> sorted{inventory.slots().begin(), inventory.slots().end()};
  swapIntoPlace(sorted, sortedItems(inventory, mode, items));
  inventory.rearrange(sorted);
  return {};
}

} // namespace dwe::game::inventory
