#include <CardDuelAdapter.hpp>
#include <CardMarket.hpp>
#include <CoreYaml.hpp>
#include <GameSession.hpp>

#include <doctest/doctest.h>

#include <cstdint>
#include <string>

#include "CardMarketRig.hpp"
#include "SessionRig.hpp"
#include "session_fixture.hpp"

namespace {

namespace session = dwe::session;
using session::PackAmount;
using session::testing::CardMarketTown;
using session::testing::errorOf;
using session::testing::session_rig::throughText;
using Market = session::testing::CardMarketRig;

constexpr std::int32_t Villa = 1;

} // namespace

TEST_CASE("a shop starts with ten packs, and an order takes its own from them") {
  const Market shop;
  const auto fire = shop.offer(CardMarketTown, 0);
  auto& counter = shop.market->counter();
  const auto& shelves = shop.market->shelves();
  CHECK(shelves.left() == 10);
  CHECK(shelves.fullIn() == 0);

  REQUIRE(counter.buy(fire, PackAmount::Five).has_value());
  CHECK(shelves.left() == 5);
  CHECK(shelves.fullIn() == 3);
  // The shelf is the shop's, whatever the pack.
  REQUIRE(counter.buy(shop.offer(CardMarketTown, 6), PackAmount::One).has_value());
  CHECK(shelves.left() == 4);
  CHECK(counter.inStock(fire, PackAmount::One));
  CHECK_FALSE(counter.inStock(fire, PackAmount::Five));
  const std::int32_t money = shop.money();
  CHECK_FALSE(counter.buy(fire, PackAmount::Five).has_value());
  CHECK_FALSE(counter.buy(fire, PackAmount::Box).has_value());
  CHECK(shop.money() == money);
  CHECK(shelves.left() == 4);

  REQUIRE(shop.market->open(Villa));
  CHECK(shelves.left() == 10);
}

TEST_CASE("each day brings two packs to every shop, up to ten") {
  const Market shop;
  auto& shelves = shop.market->shelves();
  REQUIRE(shop.market->counter().buy(shop.offer(CardMarketTown, 0), PackAmount::Box).has_value());
  REQUIRE(shop.market->counter().buy(shop.offer(Villa, 0), PackAmount::One).has_value());
  REQUIRE(shop.market->open(CardMarketTown));
  CHECK(shelves.left() == 0);
  CHECK(shelves.fullIn() == 5);
  shelves.startNewDays(1);
  CHECK(shelves.left() == 2);
  shelves.startNewDays(3);
  CHECK(shelves.left() == 8);
  CHECK_FALSE(shop.market->counter().inStock(shop.offer(CardMarketTown, 0), PackAmount::Box));
  shelves.startNewDays(4);
  CHECK(shelves.left() == 10);
  CHECK(shop.market->collection().state().shelves.empty());
}

TEST_CASE("a pack won does not come off the shelf") {
  const Market shop;
  REQUIRE(shop.market->counter().buy(shop.offer(CardMarketTown, 0), PackAmount::Box).has_value());
  for (const auto& cards : shop.market->rules().sets.front().cards) {
    for (const auto card : cards) {
      shop.systems.duels->record().addCard(card);
    }
  }
  CHECK_FALSE(shop.market->collection().giveSteps().empty());
  const auto& won = shop.market->collection().state().freePacks;
  REQUIRE_FALSE(won.empty());
  const auto pack = shop.market->rules().packNumber(won.begin()->first);
  REQUIRE(pack.has_value());
  CHECK(shop.market->counter().openFree(*pack).has_value());
  CHECK(shop.market->shelves().left() == 0);
}

TEST_CASE("the save keeps what each shelf has left, and an older save starts full") {
  const Market saving;
  REQUIRE(
      saving.market->counter().buy(saving.offer(CardMarketTown, 0), PackAmount::Five).has_value());
  auto file = saving.session->saves().saveFile();
  REQUIRE_MESSAGE(file.has_value(), errorOf(file));
  const Market loading;
  REQUIRE(loading.session->saves().loadFile(throughText(*file)).has_value());
  REQUIRE(loading.market->open(CardMarketTown));
  CHECK(loading.market->shelves().left() == 5);

  auto& section = file->sections.at(std::string{session::CardMarketRecord::SaveName}).state;
  dwe::core::YamlNode older = dwe::core::YamlNode::mapping();
  for (const dwe::core::YamlEntry& entry : section.entries()) {
    if (entry.key != "shelves") {
      older.set(entry.key, entry.value);
    }
  }
  section = older;
  const Market before;
  const auto read = before.session->saves().loadFile(throughText(*file));
  REQUIRE_MESSAGE(read.has_value(), errorOf(read));
  REQUIRE(before.market->open(CardMarketTown));
  CHECK(before.market->shelves().left() == 10);
  CHECK(before.market->collection().setRecord(0).counters.opened == 5);
}
