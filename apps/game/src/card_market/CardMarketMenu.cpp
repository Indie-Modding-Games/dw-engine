#include "CardMarketMenu.hpp"

#include <CardMarketAlbum.hpp>
#include <CardShop.hpp>

#include <algorithm>
#include <array>
#include <utility>
#include <vector>

#include "MarketCards.hpp"
#include "card_duel/CardDuelCommand.hpp"

namespace dwe::app {

namespace market = game::card_market;
using session::CardMarketTab;
using session::PackAmount;

namespace {

bool isTabbed(MarketView view) {
  return view == MarketView::Buy || view == MarketView::Sell || view == MarketView::Album;
}

bool atOrder(MarketView view) {
  return view == MarketView::Buy || view == MarketView::Pack;
}

MarketNote refusal(const session::MarketCounter& counter, const market::ShopPack& offer,
                   PackAmount amount) {
  if (!counter.price(offer, amount)) {
    return MarketNote::WonOnly;
  }
  return counter.inStock(offer, amount) ? MarketNote::NoMoney : MarketNote::NoStock;
}

} // namespace

// What the buttons do to the menu.
class MarketMoves {
public:
  explicit MarketMoves(CardMarketMenu& menu) : menu_{menu} {}

  [[nodiscard]] CardMarketMenu& menu() const { return menu_; }
  [[nodiscard]] MarketPage& page() const { return menu_.page_; }

  void show(MarketView view) {
    page().view = view;
    page().card = 0;
    page().note = MarketNote::None;
    if (view == MarketView::Sell) {
      menu_.spares_.gather(*menu_.market_, menu_.originals_);
    }
  }

  void showTab(CardMarketTab tab) {
    constexpr std::array Views{MarketView::Buy, MarketView::Sell, MarketView::Album};
    show(Views.at(static_cast<std::size_t>(tab)));
  }

  void reach(const std::vector<std::size_t>& steps) {
    if (!steps.empty()) {
      page().step = menu_.market_->rules().album.at(steps.back()).id;
    }
  }

  [[nodiscard]] const market::ShopPack& offer() const {
    return menu_.market_->shop()->packs.at(page().pack);
  }

  [[nodiscard]] bool forSale(PackAmount amount) const {
    return menu_.market_->counter().price(offer(), amount).has_value();
  }

  void choosePack(std::size_t pack) {
    page().pack = pack;
    page().note = MarketNote::None;
    if (!forSale(page().amount)) {
      page().amount = PackAmount::One;
    }
  }

  void chooseAmount(int step) {
    auto amount = static_cast<std::size_t>(page().amount);
    do {
      amount = stepCursor(amount, step, session::PackAmounts);
    } while (amount != static_cast<std::size_t>(page().amount) &&
             !forSale(static_cast<PackAmount>(amount)));
    page().amount = static_cast<PackAmount>(amount);
    page().note = MarketNote::None;
  }

  void chooseSet(std::size_t set) {
    page().album.set = set;
    page().card = 0;
  }

  // The album page of the chosen pack; the original's cards have their own in the player's page.
  void showCards() {
    const market::PackDef& pack = menu_.market_->rules().packs.at(offer().pack);
    if (!pack.sets.empty()) {
      show(MarketView::Album);
      page().album = {.set = pack.sets.front(), .missing = false};
    }
  }

  // Opens a pack won before paying for one.
  void order() {
    auto& counter = menu_.market_->counter();
    const bool won = page().amount == PackAmount::One && counter.freePacks(offer().pack) > 0;
    auto purchase = won ? counter.openFree(offer().pack) : counter.buy(offer(), page().amount);
    if (!purchase) {
      page().note = refusal(counter, offer(), page().amount);
      return;
    }
    page().purchase = std::move(purchase);
    page().step.clear();
    reach(page().purchase->steps);
    menu_.opening_.start(*page().purchase);
    show(MarketView::Opening);
    if (menu_.opening_.done()) {
      endOpening();
    }
  }

  // The opening went through: one pack shows its cards, several what they gave together.
  void endOpening() {
    const bool one = page().purchase->packs.size() == 1 && !page().purchase->boxCard;
    show(one ? MarketView::Opened : MarketView::Haul);
  }

  void leaveOpened() {
    const auto& progress =
        market::albumProgress(menu_.market_->rules(), menu_.market_->collection().owned());
    const bool finished = !page().purchase->steps.empty() && progress.done();
    show(finished ? MarketView::Complete : MarketView::Buy);
  }

  void stepCard(int step) {
    page().note = MarketNote::None;
    page().card = stepCursor(page().card, step, listedCards(menu_).size());
  }

  void look() {
    const auto cards = listedCards(menu_);
    if (page().card < cards.size() && cards[page().card].card >= 0) {
      page().behind = page().view;
      page().view = MarketView::Card;
      page().note = MarketNote::None;
    }
  }

  void handIn() {
    const auto trade = menu_.spares_.focused() == SpareFocus::Points ? session::SpareTrade::Points
                                                                     : session::SpareTrade::Bits;
    if (menu_.spares_.trade(*menu_.market_, menu_.originals_, trade)) {
      show(MarketView::Sell);
    } else {
      page().note = MarketNote::EmptySpares;
    }
  }

  // The card up close: chosen to be shiny, or taken for points.
  void takeCard(bool shiny) {
    const auto cards = shownCards(menu_);
    if (cards.empty() || cards.front().original) {
      return;
    }
    const auto card = static_cast<market::CardId>(cards.front().card);
    if (shiny) {
      static_cast<void>(menu_.market_->collection().chooseShiny(card));
      return;
    }
    const auto steps = menu_.market_->counter().exchange(card);
    page().note = steps ? MarketNote::Exchanged : MarketNote::NoPoints;
    if (steps) {
      reach(*steps);
      // It left the list of the missing ones.
      page().album.missing = false;
      const auto listed = listedCards(menu_);
      page().card = static_cast<std::size_t>(
          std::ranges::find(listed, cards.front().card, &ShownCard::card) - listed.begin());
    }
  }

private:
  CardMarketMenu& menu_;
};

// The buttons of each view.
class MarketButtons {
public:
  explicit MarketButtons(MarketMoves moves, CardSpares& spares, CardPackOpening& opening)
      : moves_{moves}, spares_{spares}, opening_{opening} {}

  void act(std::string_view action) {
    const CardDuelCommand command = parseCardDuelCommand(action);
    if (command.slot >= 0) {
      point(command.verb, static_cast<std::size_t>(command.slot));
      return;
    }
    switch (page().view) {
    case MarketView::Closed:
      return;
    case MarketView::Buy:
    case MarketView::Pack:
      atRack(action);
      return;
    case MarketView::Odds:
      if (action == "confirm" || action == "cancel" || action == "view") {
        moves_.show(MarketView::Pack);
      }
      return;
    case MarketView::Opening:
      atOpening(action);
      return;
    case MarketView::Opened:
    case MarketView::Haul:
      atOpened(action);
      return;
    case MarketView::Sell:
      atSpares(action);
      return;
    case MarketView::Album:
      atAlbum(action);
      return;
    case MarketView::Card:
      atCard(action);
      return;
    case MarketView::Complete:
      if (action == "confirm" || action == "cancel") {
        moves_.show(MarketView::Album);
      }
      return;
    }
  }

private:
  [[nodiscard]] MarketPage& page() const { return moves_.page(); }
  [[nodiscard]] const session::CardMarket& market() const { return moves_.menu().market(); }

  // A click on what the document shows.
  void point(std::string_view verb, std::size_t slot) {
    if (verb == "tab" && isTabbed(page().view) && slot >= firstTab() &&
        slot <= static_cast<std::size_t>(CardMarketTab::Album)) {
      moves_.showTab(static_cast<CardMarketTab>(slot));
    } else if (verb == "pack" && page().view == MarketView::Buy &&
               slot < market().shop()->packs.size()) {
      moves_.choosePack(slot);
    } else if (verb == "amount" && atOrder(page().view) && slot < session::PackAmounts &&
               moves_.forSale(static_cast<PackAmount>(slot))) {
      const bool again = page().amount == static_cast<PackAmount>(slot);
      page().amount = static_cast<PackAmount>(slot);
      if (again) {
        moves_.order();
      }
    } else if (verb == "set" && page().view == MarketView::Album &&
               slot < market().rules().sets.size()) {
      moves_.chooseSet(slot);
    } else if (verb == "card") {
      pointCard(slot);
    }
  }

  void pointCard(std::size_t slot) {
    if (page().view == MarketView::Sell) {
      spares_.place(slot);
      spares_.mark();
    } else if (page().view == MarketView::Opening) {
      opening_.move(static_cast<int>(slot) - static_cast<int>(opening_.show().cursor));
      opening_.confirm();
    } else if (page().view != MarketView::Card && slot < shownCards(moves_.menu()).size()) {
      page().card = slot;
      moves_.look();
    }
  }

  // A shop that exchanges cards has no rack.
  [[nodiscard]] std::size_t firstTab() const {
    return static_cast<std::size_t>(market().shop()->exchange ? CardMarketTab::Sell
                                                              : CardMarketTab::Buy);
  }

  // The tabs' keys; false for any other.
  bool turnTab(std::string_view action, CardMarketTab from) {
    const int step = action == "tab_next" ? 1 : (action == "tab_previous" ? -1 : 0);
    if (step == 0) {
      return false;
    }
    constexpr std::size_t Tabs = 3;
    const std::size_t first = firstTab();
    moves_.showTab(static_cast<CardMarketTab>(
        first + stepCursor(static_cast<std::size_t>(from) - first, step, Tabs - first)));
    return true;
  }

  void atRack(std::string_view action) {
    const bool inside = page().view == MarketView::Pack;
    if (!inside && turnTab(action, CardMarketTab::Buy)) {
      return;
    }
    if (action == "confirm") {
      moves_.order();
    } else if (action == "cancel") {
      moves_.show(inside ? MarketView::Buy : MarketView::Closed);
    } else if (action == "view") {
      moves_.show(inside ? MarketView::Odds : MarketView::Pack);
    } else if (action == "all") {
      moves_.showCards();
    } else if (const int step = arrowStep(action); step != 0) {
      if (action == "up" || action == "down" || inside) {
        moves_.chooseAmount(step);
      } else {
        moves_.choosePack(stepCursor(page().pack, step, market().shop()->packs.size()));
      }
    }
  }

  void atOpening(std::string_view action) {
    if (action == "confirm") {
      opening_.confirm();
    } else if (action == "all") {
      opening_.turnAll();
    } else if (action == "menu" || action == "cancel") {
      opening_.skip();
    } else {
      opening_.move(arrowStep(action));
    }
    if (opening_.done()) {
      moves_.endOpening();
    }
  }

  void atOpened(std::string_view action) {
    if (action == "cancel" || (action == "confirm" && page().view == MarketView::Haul)) {
      moves_.leaveOpened();
    } else if (action == "confirm") {
      moves_.order();
    } else if (action == "view") {
      moves_.look();
    } else {
      moves_.stepCard(arrowStep(action));
    }
  }

  void atSpares(std::string_view action) {
    if (turnTab(action, CardMarketTab::Sell)) {
      return;
    }
    CardSpares& spares = spares_;
    page().note = MarketNote::None;
    if (action == "cancel") {
      moves_.show(MarketView::Closed);
    } else if (action == "all") {
      spares.markAll();
    } else if (action == "view") {
      spares.focus(SpareFocus::Bits);
    } else if (action == "bits" || action == "points") {
      spares.focus(action == "bits" ? SpareFocus::Bits : SpareFocus::Points);
      moves_.handIn();
    } else if (action == "confirm") {
      if (spares.focused() == SpareFocus::Cards) {
        spares.mark();
      } else {
        moves_.handIn();
      }
    } else {
      const int step = arrowStep(action);
      const bool rows = action == "up" || action == "down";
      spares.move(rows ? 0 : step, rows ? step : 0);
    }
  }

  void atAlbum(std::string_view action) {
    if (turnTab(action, CardMarketTab::Album)) {
      return;
    }
    if (action == "cancel") {
      moves_.show(MarketView::Closed);
    } else if (action == "all") {
      page().album.missing = !page().album.missing;
      page().card = 0;
    } else if (action == "confirm" || action == "view") {
      moves_.look();
    } else if (action == "up" || action == "down") {
      moves_.chooseSet(
          stepCursor(page().album.set, arrowStep(action), market().rules().sets.size()));
    } else {
      moves_.stepCard(arrowStep(action));
    }
  }

  // Whether the card up close can be taken for points.
  [[nodiscard]] bool exchanging() const {
    const auto cards = shownCards(moves_.menu());
    return page().behind == MarketView::Album && !cards.empty() &&
           market()
               .counter()
               .exchangePrice(static_cast<market::CardId>(cards.front().card))
               .has_value();
  }

  void atCard(std::string_view action) {
    if (action == "all" || (action == "confirm" && exchanging())) {
      moves_.takeCard(action == "all");
    } else if (action == "cancel" || action == "confirm" || action == "view") {
      page().view = page().behind;
      page().note = MarketNote::None;
    } else {
      moves_.stepCard(arrowStep(action));
    }
  }

  MarketMoves moves_;
  CardSpares& spares_;
  CardPackOpening& opening_;
};

void CardMarketMenu::open(CardMarketTab tab) {
  page_ = {};
  MarketMoves moves{*this};
  moves.reach(market_->collection().giveSteps());
  if (market_->shop()->exchange && tab == CardMarketTab::Buy) {
    moves.showTab(CardMarketTab::Album);
    page_.album.missing = true;
    return;
  }
  moves.showTab(tab);
}

void CardMarketMenu::act(std::string_view action) {
  MarketButtons{MarketMoves{*this}, spares_, opening_}.act(action);
}

void CardMarketMenu::tick(double seconds, bool confirmDown) {
  if (page_.view != MarketView::Opening) {
    return;
  }
  opening_.tick(seconds, confirmDown);
  if (opening_.done()) {
    MarketMoves{*this}.endOpening();
  }
}

} // namespace dwe::app
