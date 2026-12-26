#pragma once

#include <memory>
#include <optional>
#include <string_view>

#include "card_market/CardMarketScreen.hpp"
#include "coop/trades/BulkTrades.hpp"
#include "coop/trades/TradeScreen.hpp"
#include "money_box_screen.hpp"
#include "shop/shops/CardShopScreen.hpp"
#include "shop/shops/MeritShopScreen.hpp"
#include "tournament/bracket/TournamentScheduleScreen.hpp"
#include "tournament_bracket_screen.hpp"
#include "tournament_match_screen.hpp"
#include "world_map_screen.hpp"

namespace dwe::app {

struct PlayCore;
class NatureAmbience;
class WeatherAmbience;

// The island's places to go: the tournaments, the trades, the card and merit shops, the money box,
// the world map and the weather's and the nature's sound.
struct PlayVenues {
  explicit PlayVenues(PlayCore& core);
  PlayVenues(const PlayVenues&) = delete;
  PlayVenues& operator=(const PlayVenues&) = delete;
  ~PlayVenues();

  TournamentScheduleScreen scheduleScreen;
  TournamentBracketScreen bracketScreen;
  TournamentMatchScreen matchScreen;
  TradeScreen tradeScreen;
  BulkTrades bulkTrades;
  WorldMapScreen worldMapScreen;
  // The rain's and the wind's sound under the weather (an engine improvement).
  std::unique_ptr<WeatherAmbience> weatherAmbience;
  // The nature sound of the maps (an engine addition).
  std::unique_ptr<NatureAmbience> natureAmbience;
  // The season last published to the menus (SeasonNameSetting).
  std::optional<std::string_view> seasonShown;
  CardShopScreen cardShopScreen;
  CardMarketScreen cardMarketScreen;
  MeritShopScreen meritShopScreen;
  MoneyBoxScreen moneyBoxScreen;
};

} // namespace dwe::app
