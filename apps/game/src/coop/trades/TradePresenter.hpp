#pragma once

#include <dwe/assets/digimon_table.hpp>
#include <dwe/screens/screen_settings.hpp>
#include <dwe/session/game_session.hpp>
#include <dwe/session/item_trader.hpp>

#include "TradeVisit.hpp"

namespace dwe::app {

struct TradeView {
  const session::ItemTrader& trader;
  const session::GameSession* session = nullptr;
  const assets::DigimonTable* species = nullptr;
};

// The trade_menu document's settings for the open visit.
[[nodiscard]] screens::ScreenSettings tradeSettings(const TradeView& view, const TradeVisit& visit);

} // namespace dwe::app
