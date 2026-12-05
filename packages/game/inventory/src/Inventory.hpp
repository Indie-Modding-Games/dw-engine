#pragma once

#include <CoreError.hpp>
#include <InventoryRules.hpp>
#include <InventoryStacking.hpp>
#include <ItemEffect.hpp>
#include <ItemTable.hpp>
#include <Ruleset.hpp>

#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <span>
#include <vector>

namespace dwe::game::inventory {

// What a save keeps of the inventory.
struct InventoryState {
  // Every slot the bag can have (max_slots); those past slotCount are not shown and not used.
  std::vector<std::optional<Stack>> slots;
  std::int32_t slotCount = 0;
  std::int32_t money = 0;

  friend bool operator==(const InventoryState&, const InventoryState&) = default;
};

// The player's bag and money (item.c: Inventory; MONEY). Items are handles of the session's
// data/items (table_handle.hpp); a save names them by id. The bag menu's commands, the trades and
// a defeat's loss are in InventoryBagMenu.hpp, InventoryTrade.hpp and InventoryDefeatLoss.hpp.
class Inventory {
public:
  // A new game's inventory under these rules.
  Inventory(InventoryRules rules, std::unique_ptr<StackingRule> stacking);

  // Takes the rules of a reloaded or tuned ruleset; the bag keeps its items.
  void setRules(InventoryRules rules, std::unique_ptr<StackingRule> stacking);

  [[nodiscard]] const InventoryRules& rules() const { return rules_; }

  // The usable slots, in menu order (state().slotCount of them).
  [[nodiscard]] std::span<const std::optional<Stack>> slots() const;
  [[nodiscard]] std::int32_t money() const { return state_.money; }
  [[nodiscard]] const InventoryState& state() const { return state_; }

  // Replaces the whole state, as a save holds it; refused if it does not fit the rules.
  core::Result<void> restore(InventoryState state);

  // Gives items to the bag (item.c: giveItem), as a pickup, a chest, a reward or a purchase does.
  AddResult add(assets::ItemHandle item, std::int32_t count);

  // Adds to these slots (a copy of the bag's, for a trial) by the bag's stacking rule.
  [[nodiscard]] AddResult addTo(std::span<std::optional<Stack>> slots, assets::ItemHandle item,
                                std::int32_t count) const;

  // Whether one more of the item would go in: a pickup or a chest leaves the item where it is
  // otherwise.
  [[nodiscard]] bool hasRoomFor(assets::ItemHandle item) const;

  // How many of the item the bag holds: its first stack (item.c: getItemCount).
  [[nodiscard]] std::int32_t countOf(assets::ItemHandle item) const;
  // How many of the item the bag holds in all its stacks (what shop extras show; the original only
  // reads the first stack).
  [[nodiscard]] std::int32_t totalOf(assets::ItemHandle item) const;

  // Takes `count` of the item from every stack of it; a stack that runs out leaves its slot empty
  // (item.c: removeItem).
  void remove(assets::ItemHandle item, std::int32_t count);

  // Puts these stacks in the usable slots, in order, as they are: the bag menu's moves and sorts
  // and the trades, made from the bag's own slots, go through it.
  void rearrange(std::span<const std::optional<Stack>> usable);

  // Sets the bag's size to one of the rules' slot counts (script_interp.c: set_inventory_size).
  core::Result<void> setSlotCount(std::int32_t count);

  // Adds money up to the rules' limit.
  void addMoney(std::int32_t amount);

  // Takes money, never below 0.
  void spendMoney(std::int32_t amount);

private:
  InventoryRules rules_;
  std::unique_ptr<StackingRule> stacking_;
  InventoryState state_;
};

// A new game's inventory under the `inventory` section of a ruleset.
core::Result<Inventory> inventoryFromRuleset(const ruleset::Ruleset& ruleset);

} // namespace dwe::game::inventory
