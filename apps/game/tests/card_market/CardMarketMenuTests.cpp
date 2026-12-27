#include <CardDeckShelf.hpp>
#include <CardMarket.hpp>
#include <CardShop.hpp>
#include <UiContract.hpp>
#include <UiContractEntry.hpp>

#include <doctest/doctest.h>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <initializer_list>
#include <iterator>
#include <optional>
#include <string>
#include <string_view>
#include <variant>
#include <vector>

#include "SettingValues.hpp"
#include "card_market/CardMarketMenu.hpp"
#include "card_market/CardMarketSettings.hpp"
#include "card_market/MarketCards.hpp"
#include "packages/screens/tests/ScreensTestFixture.hpp"
#include "packages/session/tests/CardMarketRig.hpp"

namespace {

namespace market = dwe::game::card_market;
namespace session = dwe::session;
namespace ui = dwe::ui;
using dwe::app::CardMarketMenu;
using dwe::app::CardMarketSources;
using dwe::app::MarketNote;
using dwe::app::MarketView;
using dwe::app::PackStage;
using dwe::app::SpareFocus;
using dwe::app::test::numberOf;

constexpr double Tick = 0.02;

struct OpenShop {
  session::testing::CardMarketRig rig;
  dwe::assets::DigimonTable species = screens_test::fixtureSpecies();
  CardMarketMenu menu{rig.market, rig.cardShop};
  CardMarketSources sources;

  explicit OpenShop(std::int32_t shop = 0,
                    session::CardMarketTab tab = session::CardMarketTab::Buy) {
    REQUIRE(rig.market->open(shop));
    menu.open(tab);
    sources.data = rig.systems.duels->data();
    sources.originals = rig.cardShop;
    sources.species = &species;
    std::ranges::transform(rig.market->rules().rolls, std::back_inserter(sources.odds),
                           market::longRunOdds);
  }

  [[nodiscard]] dwe::screens::ScreenSettings settings() const {
    return cardMarketSettings(menu, sources);
  }
  void act(std::initializer_list<std::string_view> actions) {
    for (const std::string_view action : actions) {
      menu.act(action);
    }
  }
  // Holds the confirm button until the packs are open; false when they never are.
  [[nodiscard]] bool holdThrough() {
    constexpr int MostTicks = 20000;
    menu.tick(Tick, false);
    for (int tick = 0; tick < MostTicks && menu.page().view == MarketView::Opening; ++tick) {
      menu.tick(Tick, true);
    }
    return menu.page().view != MarketView::Opening;
  }
};

// The first setting the contract of the screen does not have, or empty.
std::string undeclared(const dwe::screens::ScreenSettings& settings) {
  const auto known = [](const dwe::screens::ScreenSetting& setting) {
    return ui::findContractEntry(dwe::contract::gameUiContract(), "card_market",
                                 ui::UiContractKind::Setting, setting.name) != nullptr;
  };
  const auto found = std::ranges::find_if_not(settings, known);
  return found == settings.end() ? std::string{} : found->name;
}

} // namespace

TEST_CASE("the shop of packs opens on its rack and leaves with the cancel button") {
  OpenShop shop;
  CHECK(shop.menu.page().view == MarketView::Buy);
  shop.act({"right"});
  CHECK(shop.menu.page().pack == 1);
  shop.act({"left", "left"});
  CHECK(shop.menu.page().pack + 1 == shop.rig.market->shop()->packs.size());
  shop.act({"tab_next"});
  CHECK(shop.menu.page().view == MarketView::Sell);
  shop.act({"tab_next"});
  CHECK(shop.menu.page().view == MarketView::Album);
  shop.act({"tab:0", "view"});
  CHECK(shop.menu.page().view == MarketView::Pack);
  shop.act({"view"});
  CHECK(shop.menu.page().view == MarketView::Odds);
  shop.act({"cancel", "cancel"});
  CHECK(shop.menu.page().view == MarketView::Buy);
  shop.act({"cancel"});
  CHECK(shop.menu.page().view == MarketView::Closed);
}

TEST_CASE("holding the button after an order opens one pack or the whole box") {
  OpenShop shop;
  shop.act({"confirm"});
  REQUIRE(shop.menu.page().view == MarketView::Opening);
  CHECK(shop.menu.opening().show().stage == PackStage::Sealed);
  REQUIRE(shop.holdThrough());
  CHECK(shop.menu.page().view == MarketView::Opened);

  shop.act({"cancel", "up"});
  REQUIRE(shop.menu.page().amount == session::PackAmount::Box);
  shop.act({"confirm"});
  CHECK(shop.menu.page().view == MarketView::Buy);
  CHECK(shop.menu.page().note == MarketNote::NoStock);
  shop.rig.restock();
  shop.act({"confirm"});
  REQUIRE(shop.holdThrough());
  CHECK(shop.menu.page().view == MarketView::Haul);
  CHECK(shop.menu.page().purchase->boxCard.has_value());
}

TEST_CASE("the button that paid does not tear the pack, and skipping keeps the cards") {
  OpenShop shop;
  shop.act({"confirm"});
  constexpr int TwoSeconds = 100;
  for (int tick = 0; tick < TwoSeconds; ++tick) {
    shop.menu.tick(Tick, true);
  }
  CHECK(shop.menu.opening().show().tear == 0.0);
  const std::int32_t copies = shop.rig.copiesOwned();
  CHECK(copies == 5);
  shop.act({"menu"});
  CHECK(shop.menu.page().view == MarketView::Opened);
  CHECK(shop.rig.copiesOwned() == copies);
}

TEST_CASE("the light of a pack tells its best card and nothing better") {
  using market::Rarity;
  const auto pack = [](std::initializer_list<Rarity> rarities) {
    std::vector<session::MarketCard> cards;
    for (const Rarity rarity : rarities) {
      cards.push_back({.rarity = rarity});
    }
    return cards;
  };
  using dwe::app::PackLight;
  using dwe::app::packLight;
  CHECK(packLight(pack({Rarity::C, Rarity::C, Rarity::R, Rarity::R})) == PackLight::TwoRares);
  CHECK(packLight(pack({Rarity::R, Rarity::R, Rarity::R})) == PackLight::MoreRares);
  CHECK(packLight(pack({Rarity::C, Rarity::S})) == PackLight::S);
  CHECK(packLight(pack({Rarity::S, Rarity::Ss})) == PackLight::Ss);
}

TEST_CASE("an order without the money says so and opens nothing") {
  OpenShop shop;
  shop.rig.setMoney(1);
  shop.act({"confirm"});
  CHECK(shop.menu.page().view == MarketView::Buy);
  CHECK(shop.menu.page().note == MarketNote::NoMoney);
  CHECK(shop.rig.copiesOwned() == 0);
}

TEST_CASE("the marked spare copies are handed in and leave the list") {
  OpenShop shop;
  constexpr int Boxes = 12;
  shop.rig.setMoney(1000000);
  for (int box = 0; box < Boxes; ++box) {
    shop.rig.restock();
    REQUIRE(shop.rig.market->counter().buy(shop.rig.market->shop()->packs.at(0),
                                           session::PackAmount::Box));
  }
  shop.act({"tab:1"});
  REQUIRE_FALSE(shop.menu.spares().rows().empty());
  shop.act({"view", "confirm"});
  CHECK(shop.menu.page().note == MarketNote::EmptySpares);
  shop.act({"all"});
  const auto sum = shop.menu.spares().sum(*shop.rig.market);
  CHECK(sum.marked > 0);
  const std::int32_t money = shop.rig.money();
  shop.act({"bits"});
  CHECK(shop.rig.money() == money + sum.sum);
  CHECK(shop.menu.spares().rows().empty());
  CHECK(shop.menu.spares().focused() == SpareFocus::Cards);
}

TEST_CASE("all the shop of packs publishes is in its contract, in every view") {
  OpenShop shop;
  CHECK(undeclared(shop.settings()) == "");
  shop.act({"view"});
  CHECK(undeclared(shop.settings()) == "");
  shop.act({"view"});
  CHECK(undeclared(shop.settings()) == "");
  shop.act({"cancel", "confirm"});
  CHECK(undeclared(shop.settings()) == "");
  shop.act({"menu"});
  CHECK(undeclared(shop.settings()) == "");
  shop.act({"view"});
  REQUIRE(shop.menu.page().view == MarketView::Card);
  CHECK(undeclared(shop.settings()) == "");
  shop.act({"cancel", "cancel", "tab:1"});
  CHECK(undeclared(shop.settings()) == "");
  shop.act({"tab:2"});
  CHECK(undeclared(shop.settings()) == "");
}

TEST_CASE("the menu tells how many packs are left and when the shelf is full again") {
  OpenShop shop;
  CHECK(numberOf(shop.settings(), "card_market.shelf.left") == 10.0);
  CHECK(numberOf(shop.settings(), "card_market.shelf.full_in") == 0.0);
  shop.act({"amount:1", "confirm"});
  REQUIRE(shop.holdThrough());
  shop.act({"cancel"});
  CHECK(numberOf(shop.settings(), "card_market.shelf.size") == 10.0);
  CHECK(numberOf(shop.settings(), "card_market.shelf.left") == 5.0);
  CHECK(numberOf(shop.settings(), "card_market.shelf.per_day") == 2.0);
  CHECK(numberOf(shop.settings(), "card_market.shelf.full_in") == 3.0);
  const auto settings = shop.settings();
  CHECK(std::get<bool>(*screens_test::valueNamed(settings, "card_market.amount.1.in_stock")));
  CHECK_FALSE(std::get<bool>(*screens_test::valueNamed(settings, "card_market.amount.2.in_stock")));
}

TEST_CASE("a press long after the last one turns one card, and buys nothing more") {
  OpenShop shop;
  shop.act({"confirm", "confirm"});
  const auto wait = [&shop](int ticks) {
    for (int tick = 0; tick < ticks; ++tick) {
      shop.menu.tick(Tick, false);
    }
  };
  constexpr int TwoSeconds = 100;
  constexpr int MostPresses = 12;
  wait(TwoSeconds * 2);
  REQUIRE(shop.menu.opening().show().stage == PackStage::Backs);
  const auto turned = [&shop] {
    return std::ranges::count(shop.menu.opening().show().turned, true);
  };
  for (int press = 0; press < MostPresses && shop.menu.page().view == MarketView::Opening;
       ++press) {
    wait(TwoSeconds);
    const auto before = turned();
    shop.menu.tick(Tick, true);
    shop.act({"confirm"});
    CHECK(turned() - before <= 1);
  }
  CHECK(shop.menu.page().view == MarketView::Opened);
  CHECK(shop.rig.copiesOwned() == 5);
}

TEST_CASE("a card still face down does not tell what it is") {
  OpenShop shop;
  shop.act({"confirm", "confirm"});
  constexpr int Ticks = 400;
  for (int tick = 0; tick < Ticks && shop.menu.opening().show().stage != PackStage::Backs; ++tick) {
    shop.menu.tick(Tick, false);
  }
  REQUIRE(shop.menu.opening().show().stage == PackStage::Backs);
  const auto hidden = shop.settings();
  const auto* card = screens_test::valueNamed(hidden, "card_market.card.0.card");
  REQUIRE(card != nullptr);
  CHECK(std::get<double>(*card) == -1.0);
}

TEST_CASE("the exchange opens on the missing cards and gives the one up close for points") {
  constexpr std::int32_t Exchange = 6;
  OpenShop shop{Exchange};
  CHECK(shop.menu.page().view == MarketView::Album);
  CHECK(shop.menu.page().album.missing);
  shop.act({"tab:0"});
  CHECK(shop.menu.page().view == MarketView::Album);
  shop.act({"tab_next"});
  CHECK(shop.menu.page().view == MarketView::Sell);
  shop.act({"tab_next", "confirm"});
  REQUIRE(shop.menu.page().view == MarketView::Card);
  CHECK(undeclared(shop.settings()) == "");
  shop.act({"confirm"});
  CHECK(shop.menu.page().note == MarketNote::NoPoints);
  CHECK(shop.rig.copiesOwned() == 0);

  constexpr market::CardId Super = 0;
  constexpr int Copies = 9;
  for (int copy = 0; copy < Copies; ++copy) {
    shop.rig.systems.duels->record().addCard(Super);
  }
  REQUIRE(shop.rig.market->counter().trade({{Super, 5}}, session::SpareTrade::Points));
  shop.act({"confirm"});
  CHECK(shop.menu.page().note == MarketNote::Exchanged);
  CHECK(shop.menu.page().view == MarketView::Card);
  CHECK(shop.rig.copiesOwned() == 5);
  shop.act({"cancel"});
  CHECK(shop.menu.page().view == MarketView::Album);
}

TEST_CASE("an opened card tells how many copies the deck in use has of it") {
  OpenShop shop;
  shop.act({"confirm"});
  REQUIRE(shop.holdThrough());
  CHECK(numberOf(shop.settings(), "card_market.card.0.in_deck") == -1.0);

  dwe::game::card_duel::DeckShelf shelf{std::vector<dwe::game::card_duel::NamedDeck>(1), 0};
  shop.sources.decks = &shelf;
  CHECK(undeclared(shop.settings()) == "");
  const auto card = static_cast<dwe::game::card_duel::CardId>(listedCards(shop.menu).front().card);
  auto& deck = *shelf.cards(shelf.inUse());
  CHECK(deck.empty());
  CHECK(numberOf(shop.settings(), "card_market.card.0.in_deck") == 0.0);
  deck[card] = 2;
  CHECK(numberOf(shop.settings(), "card_market.card.0.in_deck") == 2.0);
}
