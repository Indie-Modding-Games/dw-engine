#include <GameSession.hpp>
#include <Inventory.hpp>
#include <InventoryAdapter.hpp>
#include <InventoryShop.hpp>
#include <PartnerState.hpp>
#include <SaveAutosave.hpp>

#include <doctest/doctest.h>

#include <algorithm>
#include <cstdint>
#include <ostream>
#include <string_view>

#include "AdapterRig.hpp"
#include "InventoryAdapterRig.hpp"

namespace items = dwe::game::inventory::testing;
using dwe::game::partner::PartnerState;
using dwe::game::save::AutosaveReason;
using dwe::game::save::MemorySaveStorage;
using dwe::session::GameSession;
using dwe::session::testing::autosavedFor;
using dwe::session::testing::errorOf;
using dwe::session::testing::TestPacks;
using namespace dwe::session::testing::inventory_rig;

namespace {

// The shop triggers of a story where every item is in stock.
class AllInStock final : public dwe::game::inventory::StockTriggers {
public:
  [[nodiscard]] bool isSet(std::int32_t /*trigger*/) const override { return true; }
};

bool autosaveRequested(GameSession& session, AutosaveReason reason) {
  return autosavedFor(session, reason);
}

} // namespace

TEST_CASE(
    "a new game's bag is the original's: 10 slots, no money and no items, as script dg 193 leaves it") {
  const TestPacks packs;
  InventoryRigAdapters adapters;
  auto session = sessionWithItems(packs, adapters);
  const auto& bag = adapters.inventory->inventory();
  CHECK(bag.state().slotCount == 10);
  CHECK(bag.money() == 0);
  CHECK(std::ranges::none_of(bag.slots(), [](const auto& slot) { return slot.has_value(); }));
}

TEST_CASE("the session puts a ruleset's new-game items in the bag, and refuses an unknown one") {
  const TestPacks packs;
  InventoryRigAdapters adapters;
  auto session = sessionWithItems(packs, adapters);
  REQUIRE(session->rules()
              .store()
              .setValue("inventory", "bag.new_game_items",
                        "[{item: tonic, count: 3}, {item: bun, count: 2}]")
              .has_value());
  session->tick(dwe::session::testing::Tick);
  REQUIRE(session->startNewGame().has_value());
  CHECK(adapters.inventory->inventory().countOf(items::handleOf(items::Tonic)) == 3);
  CHECK(adapters.inventory->inventory().countOf(items::handleOf(items::Bun)) == 2);

  REQUIRE(session->rules()
              .store()
              .setValue("inventory", "bag.new_game_items", "[{item: 'mymod:lantern', count: 1}]")
              .has_value());
  session->tick(dwe::session::testing::Tick);
  CHECK_FALSE(session->startNewGame().has_value());
}

TEST_CASE("buying a key item asks for the key item autosave; a baby buys at the discount") {
  const TestPacks packs;
  MemorySaveStorage storage;
  InventoryRigAdapters adapters;
  auto session = sessionWithItems(packs, adapters, &storage);
  adapters.inventory->inventory().addMoney(InventoryRigBits);
  const AllInStock stock;
  const auto bought = adapters.inventory->buy(*session, items::handleOf(items::Rod), 1, stock);
  REQUIRE_MESSAGE(bought.has_value(), errorOf(bought));
  CHECK(bought->keyItem);
  CHECK(bought->saved == 0);
  CHECK(autosaveRequested(*session, AutosaveReason::KeyItem));

  PartnerState state = session->partner().state();
  state.species = "bota";
  REQUIRE(session->partner().lineage().restore(state).has_value());
  const auto discounted =
      adapters.inventory->buy(*session, items::handleOf(items::Tonic), 1, stock);
  REQUIRE_MESSAGE(discounted.has_value(), errorOf(discounted));
  CHECK(discounted->saved > 0);
}

TEST_CASE("without fair trades the shops pay the original's half, in this game and in a new one") {
  const TestPacks packs;
  InventoryRigAdapters adapters;
  auto session = sessionWithItems(packs, adapters);
  REQUIRE(session->rules()
              .store()
              .setValue("inventory", "fair_trades.sell", "[{item: tonic, price: 7}]")
              .has_value());
  session->tick(dwe::session::testing::Tick);
  const auto tonic = [&adapters] {
    return dwe::game::inventory::sellPrice(
        adapters.inventory->inventory(),
        adapters.inventory->items().at(items::handleOf(items::Tonic)));
  };
  const std::int32_t half = adapters.inventory->items().at(items::handleOf(items::Tonic)).value /
                            adapters.inventory->inventory().rules().shop.sellDivisor;
  REQUIRE(half != 7);
  CHECK(tonic() == 7);
  adapters.inventory->inventory().add(items::handleOf(items::Bun), 2);
  REQUIRE(adapters.inventory->setFairTrades(false).has_value());
  CHECK(tonic() == half);
  CHECK(adapters.inventory->inventory().countOf(items::handleOf(items::Bun)) == 2);
  REQUIRE(session->startNewGame().has_value());
  CHECK(tonic() == half);
  REQUIRE(adapters.inventory->setFairTrades(true).has_value());
  CHECK(tonic() == 7);
}

TEST_CASE(
    "a defeat takes stacks with the session's random numbers: the same seed loses the same ones") {
  const TestPacks packs;
  InventoryRigAdapters first;
  InventoryRigAdapters second;
  auto one = sessionWithItems(packs, first);
  auto two = sessionWithItems(packs, second);
  for (const std::string_view item :
       {items::Tonic, items::Bun, items::Steak, items::BrainChip, items::Toilet}) {
    first.inventory->inventory().add(items::handleOf(item), 1);
    second.inventory->inventory().add(items::handleOf(item), 1);
  }
  const auto lost = first.inventory->loseOnDefeat(*one);
  CHECK_FALSE(lost.empty());
  CHECK(lost == second.inventory->loseOnDefeat(*two));
}

TEST_CASE("the inventory adapter registers the inventory and item_use sections' checks") {
  const TestPacks packs;
  InventoryRigAdapters adapters;
  auto session = sessionWithItems(packs, adapters);
  CHECK_FALSE(session->rules()
                  .store()
                  .setValue("inventory", "bag.new_game_items", "[{item: tonic, count: 0}]")
                  .has_value());
  CHECK_FALSE(
      session->rules().store().setValue("item_use", "meals", "[{from: 70, to: 38}]").has_value());
}
