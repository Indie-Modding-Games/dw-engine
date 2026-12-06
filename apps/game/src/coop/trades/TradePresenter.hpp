#pragma once

#include <DigimonTable.hpp>
#include <GameSession.hpp>
#include <ItemTrader.hpp>
#include <ScreenSettings.hpp>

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
