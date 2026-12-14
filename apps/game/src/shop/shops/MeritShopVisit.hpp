#pragma once

#include <ItemTable.hpp>

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>

#include "bulk_amount.hpp"
#include "inventory/bag/DiscardScreen.hpp"

namespace dwe::app {

// openMeritShop's states.
enum class MeritShopPhase : std::uint8_t {
  Closed,
  Greeting,   // state 0: line 0
  Choice,     // state 3: the player's three choices, the points box up
  CardList,   // state 4: the card list, line 5 over it
  CardWorth,  // createMeritCardTradeDialogue: the card's worth, the list still up
  CardChoice, // state 7: give it or cancel
  ItemList,   // state 5: the item list, line 6 over it
  ItemChoice, // state 0xb: OK or cancel
  // The bulk trades option: how many copies of the card to give, or items to take.
  CardAmount,
  ItemAmount,
};

[[nodiscard]] std::string_view meritShopPhaseName(MeritShopPhase phase);

// Where an open merit exchange stands.
struct MeritShopVisit {
  MeritShopPhase phase = MeritShopPhase::Closed;
  // The keeper (variable 254's NPC, by species) and the map, for the trade's sound.
  std::string keeperSpecies;
  std::string mapId;
  // The card or item list (createCardMenu, createItemMenu): six rows at a time.
  DiscardListView list;
  // DIALOGUE_SELECTION.current of the open choice.
  std::int32_t choice = 0;
  // SHOP_ITEM_TYPE and SHOP_VARIABLE: the card picked and its worth, or the item picked.
  std::optional<std::int32_t> card;
  std::int32_t worth = 0;
  std::optional<assets::ItemHandle> item;
  // The bulk trades option: the count being picked, then the count the yes trades.
  BulkAmount amount;
  std::int32_t count = 1;
  bool jumpHeld = false;
};

} // namespace dwe::app
