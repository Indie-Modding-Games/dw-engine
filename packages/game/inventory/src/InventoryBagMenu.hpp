#pragma once

#include <CoreError.hpp>
#include <Inventory.hpp>
#include <ItemTable.hpp>

#include <cstddef>

// The bag menu's commands on an inventory (inventory.c).
namespace dwe::game::inventory {

// Swaps two slots (inventory.c: the menu's move, moveItem).
core::Result<void> moveSlot(Inventory& inventory, std::size_t from, std::size_t to);

// Throws away a slot's whole stack: only in the field and only droppable items (inventory.c:
// selectOptionMenu, selectDropItem). As the original's removeItem, every other stack of the item
// loses as many as the slot held.
core::Result<void> discardSlot(Inventory& inventory, std::size_t slot,
                               const assets::ItemTable& items, UseContext context);

// Sorts the bag with one of the rules' orders (inventory.c: sortItems).
core::Result<void> sortBag(Inventory& inventory, std::size_t mode, const assets::ItemTable& items);

} // namespace dwe::game::inventory
