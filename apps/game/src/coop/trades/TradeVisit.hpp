#pragma once

#include <cstdint>
#include <string_view>

#include "bulk_amount.hpp"

namespace dwe::app {

// The trade menu's cursor (ItemMenuBox of openMojyamonShop): the rows do not scroll and the
// cursor stops at the ends (itemMenuCursorUp and itemMenuCursorDown).
struct TradeCursor {
  std::int32_t row = 0;

  void up() { row = row > 0 ? row - 1 : 0; }
  void down(std::int32_t count) { row = row + 1 < count ? row + 1 : row; }
};

// The visit's steps (openMojyamonShop's states).
enum class TradePhase : std::uint8_t {
  Closed,
  Greeting, // state 0: line 8
  List,     // state 3: the menu, line 9 under it
  Confirm,  // tickMojyaTradeMenu's confirm: line 11 with the offered item
  Choice,   // state 4: the yes-or-no
  Thanks,   // state 5: line 13, the trade made
  BagFull,  // state 5: line 14, the bag did not take the item
  Farewell, // state 6: line 10
  Amount,   // the bulk trade's "How many?" (an engine improvement), before line 11
};

[[nodiscard]] std::string_view tradePhaseName(TradePhase phase);

// Where an open trade visit stands.
struct TradeVisit {
  TradePhase phase = TradePhase::Closed;
  TradeCursor cursor;
  // DIALOGUE_SELECTION.current: 0 yes, 1 no.
  std::int32_t choice = 0;
  bool jumpHeld = false;
  // The bulk trade's count while it is picked, and the trades the yes makes.
  BulkAmount amount;
  std::int32_t count = 1;
  // Whether the story waits for the visit to close.
  bool waiting = false;
};

} // namespace dwe::app
