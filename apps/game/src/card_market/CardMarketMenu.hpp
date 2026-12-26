#pragma once

#include <CardMarket.hpp>
#include <StoryScenes.hpp>

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>

#include "CardPackOpening.hpp"
#include "CardSpares.hpp"

namespace dwe::session {
class CardShop;
}

namespace dwe::app {

enum class MarketView : std::uint8_t {
  Closed,
  Buy,
  Pack,
  Odds,
  Opening,
  Opened,
  Haul,
  Sell,
  Album,
  Card,
  Complete
};

enum class MarketNote : std::uint8_t {
  None,
  NoMoney,
  EmptySpares,
  WonOnly,
  NoStock,
  NoPoints,
  Exchanged,
  InDeck
};

// The album's page: a set, its cards or the ones missing, and the chosen one.
struct AlbumPage {
  std::size_t set = 0;
  bool missing = false;
};

// Where the menu is and what is chosen in it.
struct MarketPage {
  MarketView view = MarketView::Closed;
  // The view a card seen up close was opened from.
  MarketView behind = MarketView::Closed;
  MarketNote note = MarketNote::None;
  std::size_t pack = 0;
  session::PackAmount amount = session::PackAmount::One;
  // What the last order opened.
  std::optional<session::PackPurchase> purchase;
  AlbumPage album;
  // The chosen one of the cards shown.
  std::size_t card = 0;
  // The step of the collection reached last, until the shop closes.
  std::string step;

  // The view whose cards are shown.
  [[nodiscard]] MarketView listed() const { return view == MarketView::Card ? behind : view; }
};

// The menu of the shops of card packs: the rack and what an order opens, the spares and the album.
// It moves the open shop of session::CardMarket and draws nothing.
class CardMarketMenu {
public:
  CardMarketMenu(session::CardMarket* market, session::CardShop* originals)
      : market_{market}, originals_{originals} {}

  // Opens on a tab of the shop the market has open.
  void open(session::CardMarketTab tab);
  // A button of the document (card_market_action).
  void act(std::string_view action);
  // Once per engine tick: the opening's course, which the held confirm button hurries.
  void tick(double seconds, bool confirmDown);
  // What a button that is not the shop's answered.
  void tell(MarketNote note) { page_.note = note; }

  [[nodiscard]] const MarketPage& page() const { return page_; }
  [[nodiscard]] const session::CardMarket& market() const { return *market_; }
  [[nodiscard]] const CardPackOpening& opening() const { return opening_; }
  [[nodiscard]] const CardSpares& spares() const { return spares_; }

private:
  friend class MarketMoves;

  session::CardMarket* market_;
  session::CardShop* originals_;
  MarketPage page_;
  CardPackOpening opening_;
  CardSpares spares_;
};

} // namespace dwe::app
