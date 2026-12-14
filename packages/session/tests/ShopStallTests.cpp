#include <CoreYaml.hpp>
#include <GameSession.hpp>
#include <InventoryAdapter.hpp>
#include <ItemTable.hpp>
#include <ShopCounter.hpp>
#include <ShopStall.hpp>
#include <StoryAdapter.hpp>
#include <YamlReader.hpp>

#include <doctest/doctest.h>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <ranges>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "adapter_fixture.hpp"
#include "packages/game/inventory/tests/fixture.hpp"
#include "session_fixture.hpp"

namespace items = dwe::game::inventory::testing;
using dwe::game::evolution::testing::TableFixture;
using dwe::session::testing::evolutionAdapter;
using dwe::session::testing::newGameWith;
using dwe::session::testing::TestPacks;

namespace {

// The game pack's first stall sells giant_meat: the made-up tonic (100 bits) takes its id.
constexpr std::string_view StallItem = "giant_meat";

dwe::assets::ItemTable stallItems() {
  auto entries = std::ranges::to<std::vector>(items::fixtureItems().entries());
  std::ranges::find(entries, items::Tonic, &dwe::assets::ItemEntry::id)->id = StallItem;
  return dwe::assets::ItemTable{std::move(entries)};
}

// Makes a system of its description and hands it to the session's list.
template <typename System, typename Desc>
System* adopt(std::vector<std::unique_ptr<dwe::session::SessionSystem>>& systems, Desc desc) {
  auto system = std::make_unique<System>(std::move(desc));
  System* kept = system.get();
  systems.push_back(std::move(system));
  return kept;
}

// A new game on the game's rules with the bag and the shop counter.
struct Counter {
  TestPacks packs;
  dwe::session::StoryAdapter story{dwe::session::StoryAdapterDesc{.files = &packs.files()}};
  std::unique_ptr<dwe::session::GameSession> session;
  dwe::session::InventoryAdapter* inventory = nullptr;
  dwe::session::ShopCounter* shop = nullptr;

  Counter() {
    namespace ds = dwe::session;
    const TableFixture forms;
    std::vector<std::unique_ptr<ds::SessionSystem>> systems;
    auto evolution = evolutionAdapter(packs, forms);
    ds::EvolutionAdapter* evolving = evolution.get();
    systems.push_back(std::move(evolution));
    inventory = adopt<ds::InventoryAdapter>(
        systems, ds::InventoryAdapterDesc{.files = &packs.files(),
                                          .items = stallItems(),
                                          .effects = items::fixtureEffects(),
                                          .evolution = evolving});
    shop = adopt<ds::ShopCounter>(systems, ds::ShopCounterDesc{.files = &packs.files(),
                                                               .lineCache = nullptr,
                                                               .inventory = inventory,
                                                               .story = &story});
    session = newGameWith(packs, std::move(systems));
  }

  [[nodiscard]] dwe::assets::ItemHandle item(std::string_view id) const {
    return inventory->items().handleOf(id).value();
  }
};

dwe::session::ShopVisit stallVisit(std::size_t stall) {
  return {.ownerless = true, .keeperSpecies = {}, .recycle = false, .stall = stall};
}

} // namespace

TEST_CASE("the shop section's stalls are lists of item ids, none when it leaves them out") {
  dwe::assets::YamlReader reader;
  const auto listed = dwe::core::parseYaml("stalls:\n  - [giant_meat]\n  - [supercarrot, "
                                           "my_mod:radish]\n");
  REQUIRE(listed.has_value());
  const std::vector<dwe::session::ShopStall> stalls = dwe::session::readShopStalls(reader, *listed);
  REQUIRE(stalls.size() == 2);
  CHECK(stalls[0].items == std::vector<std::string>{"giant_meat"});
  CHECK(stalls[1].items == std::vector<std::string>{"supercarrot", "my_mod:radish"});
  const auto none = dwe::core::parseYaml("amount_step: 10\n");
  REQUIRE(none.has_value());
  CHECK(dwe::session::readShopStalls(reader, *none).empty());
}

TEST_CASE("a stall sells only its items at their full value and any amount the money covers") {
  const Counter counter;
  REQUIRE(counter.shop->available());
  REQUIRE(counter.shop->rules().stalls.size() >= 2);
  counter.inventory->inventory().addMoney(1000);
  counter.shop->open(stallVisit(0));
  REQUIRE(counter.shop->visit().has_value());
  CHECK(counter.shop->atStall());
  CHECK_FALSE(counter.shop->recycling());
  const auto stock = counter.shop->trade().stock();
  REQUIRE(stock.size() == 1);
  const dwe::assets::ItemHandle meat = counter.item(StallItem);
  CHECK(stock[0].item == meat);
  CHECK(stock[0].buyable);
  CHECK(counter.shop->trade().shownBuyPrice(meat) == 100);
  const std::int32_t money = counter.shop->trade().money();
  CHECK(counter.shop->trade().maxPurchase(*counter.session, meat) == money / 100);
  const auto bought = counter.shop->trade().buy(*counter.session, meat, 4);
  REQUIRE(bought.has_value());
  CHECK(bought->paid == 400);
  CHECK(bought->saved == 0);
  CHECK(counter.shop->trade().owned(meat) == 4);
  CHECK(counter.shop->trade().money() == money - 400);
  // An item the stall does not list is not sold there.
  CHECK_FALSE(counter.shop->trade().buy(*counter.session, counter.item(items::Bun), 1).has_value());
}

TEST_CASE("a stall the shop section does not have closes at once") {
  const Counter counter;
  counter.shop->open(stallVisit(counter.shop->rules().stalls.size()));
  CHECK_FALSE(counter.shop->visit().has_value());
  CHECK_FALSE(counter.shop->atStall());
}
