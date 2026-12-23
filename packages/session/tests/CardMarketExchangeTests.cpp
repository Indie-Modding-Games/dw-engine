#include <CardDuelAdapter.hpp>
#include <CardMarket.hpp>

#include <doctest/doctest.h>

#include <cstddef>
#include <cstdint>

#include "CardMarketRig.hpp"

namespace {

namespace market = dwe::game::card_market;
using dwe::session::SpareTrade;
using dwe::session::testing::CardMarketTown;
using Market = dwe::session::testing::CardMarketRig;

constexpr std::int32_t Exchange = 6;
constexpr market::CardId SuperRare = 0;

} // namespace

TEST_CASE("a card is chosen for the points of the spare ones, where the shop exchanges them") {
  const Market shop;
  auto& counter = shop.market->counter();
  const auto& collection = shop.market->collection();
  constexpr int Copies = 8;
  for (int copy = 0; copy < Copies; ++copy) {
    shop.systems.duels->record().addCard(SuperRare);
  }
  REQUIRE(shop.market->open(CardMarketTown));
  CHECK_FALSE(counter.exchangePrice(SuperRare).has_value());
  REQUIRE(counter.trade({{SuperRare, 4}}, SpareTrade::Points));
  CHECK(collection.state().points == 320);
  CHECK_FALSE(counter.exchange(SuperRare).has_value());

  REQUIRE(shop.market->open(Exchange));
  CHECK(counter.exchangePrice(SuperRare) == 300);
  const std::int32_t money = shop.money();
  REQUIRE(counter.exchange(SuperRare).has_value());
  CHECK(collection.state().points == 20);
  CHECK(collection.owned().at(SuperRare) == 5);
  CHECK(shop.money() == money);
  CHECK_FALSE(counter.exchange(SuperRare).has_value());
  CHECK(collection.owned().at(SuperRare) == 5);
}

TEST_CASE("every card has a price in points, the ones no pack holds too") {
  const Market shop;
  REQUIRE(shop.market->open(Exchange));
  const auto& rules = shop.market->rules();
  std::int32_t story = 0;
  for (const auto& set : rules.sets) {
    for (std::size_t rarity = 0; rarity < set.cards.size(); ++rarity) {
      for (const market::CardId card : set.cards.at(rarity)) {
        CHECK(shop.market->counter().exchangePrice(card) == rules.exchange.at(rarity));
        story += set.id == "story" ? rules.exchange.at(rarity) : 0;
      }
    }
  }
  CHECK(story == 993);
}
