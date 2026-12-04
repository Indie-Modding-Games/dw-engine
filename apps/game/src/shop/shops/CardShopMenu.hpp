#pragma once

#include <dwe/session/card_shop.hpp>

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "bulk_amount.hpp"
#include "inventory/bag/DiscardScreen.hpp"

namespace dwe::app {

enum class CardShopPhase : std::uint8_t { Closed, Talk, List, Confirm, Amount, Packs, Summary };

[[nodiscard]] std::string_view cardShopPhaseName(CardShopPhase phase);

// A row of the list as the window shows it: the card (none for an empty row), the price shown,
// the copies (the sell list's count), whether it can be picked and whether the player holds none.
struct CardShopRow {
  std::optional<std::int32_t> card;
  std::int32_t price = 0;
  std::int32_t copies = 0;
  bool choosable = false;
  bool unheld = false;
};

// Where an open card menu stands.
struct CardShopMenu {
  CardShopPhase phase = CardShopPhase::Closed;
  session::CardShopKind kind = session::CardShopKind::Buy;
  // The keeper (variable 254's NPC, by species) and the map, for the trade's sound.
  std::string keeperSpecies;
  std::string mapId;
  // createCardMenu's list: six rows shown at a time, as the item menus.
  DiscardListView list;
  // SHOP_AMOUNT in the "is it OK?" box: 0 yes, 1 no.
  std::int32_t choice = 0;
  // SHOP_AMOUNT in the amount box, and the card it sells.
  std::int32_t amount = 0;
  std::optional<std::int32_t> picked;
  // The bulk purchase: how many packs, and what they gave.
  BulkAmount packs;
  std::int32_t packsOpened = 0;
  std::int32_t cardsDrawn = 0;
  std::vector<session::PackSummaryRow> summary;
  bool jumpHeld = false;
  bool tenHeld = false;
  // Whether the story waits for the menu to close.
  bool waiting = false;
};

} // namespace dwe::app
