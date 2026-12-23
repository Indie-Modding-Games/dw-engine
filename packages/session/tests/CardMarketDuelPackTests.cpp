#include <CardDuelAdapter.hpp>
#include <CardMarket.hpp>

#include <doctest/doctest.h>

#include <cstddef>
#include <cstdint>

#include "CardMarketRig.hpp"

namespace {

using dwe::session::CardMarketRecord;
using dwe::session::testing::CardMarketTown;
using Market = dwe::session::testing::CardMarketRig;

// The cards of the sets that have a pack: the story's come from elsewhere.
constexpr std::int32_t PackCards = 260;

} // namespace

TEST_CASE("every ten duels won at the hardest level give a pack that is not sold") {
  const Market shop;
  const auto champion = shop.market->rules().packNumber("champion");
  REQUIRE(champion.has_value());
  const auto& pack = shop.market->rules().packs.at(*champion);
  CHECK(pack.duelWins == 10);
  auto& wins = shop.systems.duels->record().stats().trainingWins;
  auto& collection = shop.market->collection();
  const auto& counter = shop.market->counter();

  wins.front() = 40;
  wins.back() = 9;
  REQUIRE(shop.market->open(CardMarketTown));
  CHECK(counter.freePacks(*champion) == 0);
  CHECK(collection.duelWins(pack) == 9);

  wins.back() = 23;
  REQUIRE(shop.market->open(CardMarketTown));
  CHECK(counter.freePacks(*champion) == 2);
  CHECK(collection.duelWins(pack) == 3);
  REQUIRE(shop.market->open(CardMarketTown));
  CHECK(counter.freePacks(*champion) == 2);

  const auto opened = shop.market->counter().openFree(*champion);
  REQUIRE(opened.has_value());
  CHECK(opened->before.total == PackCards);
  CHECK(opened->after.total == PackCards);

  CardMarketRecord older;
  auto saved = CardMarketRecord{};
  saved.state() = collection.state();
  const auto written = saved.write();
  REQUIRE(written.has_value());
  REQUIRE(older.read(*written).has_value());
  CHECK(older.state() == collection.state());
}
