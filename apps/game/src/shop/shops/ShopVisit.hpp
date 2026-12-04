#pragma once

#include <dwe/assets/item_table.hpp>

#include <cstdint>
#include <optional>
#include <string_view>

namespace dwe::app {

// openShop's states: what the keeper says, the choice, the item list and the amount box.
enum class ShopPhase : std::uint8_t { Closed, Talk, Choice, List, Amount, Description };
enum class ShopMode : std::uint8_t { Buy, Sell };
// Where a keeper's line goes once the player reads it.
enum class ShopAfter : std::uint8_t { Choice, SoldOut, Leave, Close };

[[nodiscard]] std::string_view shopPhaseName(ShopPhase phase);

// A row of the shop's item list.
struct ShopRow {
  assets::ItemHandle item;
  std::int32_t price = 0;
  std::int32_t count = 0;
  // How many the bag holds (shop extras).
  std::int32_t owned = 0;
  bool enabled = false;
};

// Where a shop visit stands.
struct ShopVisit {
  ShopPhase phase = ShopPhase::Closed;
  ShopMode mode = ShopMode::Buy;
  ShopAfter after = ShopAfter::Choice;
  std::int32_t line = 0;
  // MAIN_D_80134F74: whether the player traded on this visit, for the farewell.
  bool traded = false;
  // SHOP_VARIABLE: what the last baby discount saved, for its line.
  std::int32_t saved = 0;
  // Whether the money box is up (createShopBitsBox at the first choice, triggerBoxCloseFlag(2) at
  // the farewell).
  bool bitsShown = false;
  std::optional<assets::ItemHandle> picked;
  std::int32_t amount = 0;
  // The list row under the cursor (the document's shop_cursor), -1 for none: the item whose
  // description pause opens.
  std::int32_t cursor = -1;

  // A visit starts with nothing traded or picked.
  void restart();
  void talk(std::int32_t keeperLine, ShopAfter then);
  void setPhase(ShopPhase next);
};

} // namespace dwe::app
