#include <BattleAdapter.hpp>
#include <BattleMoves.hpp>
#include <InventoryAdapter.hpp>
#include <NameKeys.hpp>

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "coop/trades/BulkTrades.hpp"
#include "fishing/fishing/FishingScreen.hpp"
#include "play/RulesetSpecies.hpp"
#include "play/session/PlayChoices.hpp"
#include "play/session/PlayCoopApi.hpp"
#include "play/session/PlayHudMarks.hpp"
#include "play/session/PlayParts.hpp"
#include "play/session/PlayQueries.hpp"
#include "session_start.hpp"

namespace dwe::app {

namespace {

// inventory.c: selectOptionMenu: an item whose item_color is 1 (battle) or 2 (both) is used in a
// battle.
bool throwable(const assets::ItemEntry& entry) {
  return entry.itemColor == 1 || entry.itemColor == 2;
}

} // namespace

const game::battle::MoveCatalog* PlayCoopItems::coopMoves() const {
  return parts_.core.game.systems.raising.battle != nullptr ? &parts_.core.game.systems.raising.battle->catalog()
                                                    : nullptr;
}

std::vector<std::pair<std::string, std::int32_t>> PlayCoopItems::coopThrowableItems() const {
  std::vector<std::pair<std::string, std::int32_t>> items;
  const session::InventoryAdapter* inventory = parts_.core.game.systems.raising.inventory;
  if (inventory == nullptr) {
    return items;
  }
  for (const auto& stack : inventory->inventory().slots()) {
    if (!stack || stack->count <= 0) {
      continue;
    }
    const assets::ItemEntry& entry = inventory->items().at(stack->item);
    if (throwable(entry)) {
      items.emplace_back(entry.id, stack->count);
    }
  }
  return items;
}

screens::NameKeys PlayCoopItems::coopNameKeys() const {
  const session::InventoryAdapter* inventory = parts_.core.game.systems.raising.inventory;
  return {parts_.core.species.table(), inventory != nullptr ? &inventory->items() : nullptr,
          coopMoves()};
}

session::InventoryAdapter* PlayCoopItems::coopInventory() {
  return parts_.core.game.systems.raising.inventory;
}

const session::InventoryAdapter* PlayCoopItems::coopInventory() const {
  return parts_.core.game.systems.raising.inventory;
}

bool PlayCoopItems::takeCoopItem(std::string_view itemId) {
  session::InventoryAdapter* inventory = parts_.core.game.systems.raising.inventory;
  if (inventory == nullptr) {
    return false;
  }
  const auto item = inventory->items().handleOf(itemId);
  if (!item) {
    return false;
  }
  for (const auto& stack : inventory->inventory().slots()) {
    if (stack && stack->item == *item && stack->count > 0) {
      inventory->inventory().remove(*item, 1);
      return true;
    }
  }
  return false;
}

} // namespace dwe::app
