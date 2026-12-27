#include <FieldItemPlacement.hpp>
#include <Inventory.hpp>
#include <InventoryAdapter.hpp>
#include <ItemKeeper.hpp>
#include <ItemTable.hpp>
#include <PlayerToolsAdapter.hpp>
#include <SessionFieldFacts.hpp>
#include <StoryItem.hpp>

#include <doctest/doctest.h>

#include <algorithm>
#include <cstdint>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "StoryItemRig.hpp"
#include "adapter_fixture.hpp"
#include "packages/game/inventory/tests/fixture.hpp"

namespace items = dwe::game::inventory::testing;
using dwe::assets::ItemEntry;
using dwe::assets::ItemTable;
using dwe::session::KeeperAmount;
using dwe::session::KeeperSide;
using dwe::session::StoryItem;
using dwe::session::testing::TestPacks;
using dwe::session::testing::story_item_rig::ItemStory;
using dwe::session::testing::story_item_rig::storyWithItems;

namespace {

constexpr std::string_view Claw = "my_mod:claw";
// The number the engine gave the pack's item: past the original's, never one of them.
constexpr std::int32_t ClawNumber = 131;
constexpr std::int32_t FluteNumber = 115;

// The made-up items and one a pack adds.
ItemTable itemsWithClaw() {
  std::vector<ItemEntry> entries{items::fixtureItems().entries().begin(),
                                 items::fixtureItems().entries().end()};
  entries.push_back({.id = std::string{Claw},
                     .index = ClawNumber,
                     .originalIndex = false,
                     .value = 10,
                     .meritValue = 0,
                     .sortingValue = 5,
                     .itemColor = 0,
                     .droppable = 1});
  return ItemTable{std::move(entries)};
}

// The made-up items and the original's flute, one of the player page's tools.
ItemTable itemsWithFlute() {
  std::vector<ItemEntry> entries{items::fixtureItems().entries().begin(),
                                 items::fixtureItems().entries().end()};
  std::erase_if(entries, [](const ItemEntry& entry) { return entry.index == FluteNumber; });
  entries.push_back({.id = "blue_flute", .index = FluteNumber, .droppable = 0});
  return ItemTable{std::move(entries)};
}

} // namespace

TEST_CASE("the bag's story orders and reads take an item's id or the original's number") {
  const TestPacks packs;
  const ItemStory game = storyWithItems(packs, itemsWithClaw(), true);
  game.run(R"lua(
    story.give_item("my_mod:claw", 3)
    assert(story.items("my_mod:claw") == 3)
    story.remove_item("my_mod:claw", 1)
    assert(story.items("my_mod:claw") == 2)
    assert(story.items_with_keeper("my_mod:claw") == 2)
    story.give_item(39, 1)
    assert(story.items(39) == 1)
    assert(story.items("steak") == 1)
  )lua");

  const auto claw = game.inventory->items().handleOf(Claw);
  REQUIRE(claw.has_value());
  const auto rows = game.keeper->store().bagRows();
  const auto row =
      std::ranges::find_if(rows, [&](const auto& found) { return found && found->item == *claw; });
  REQUIRE(row != rows.end());
  REQUIRE(game.keeper->store().move(KeeperSide::Bag, **row, KeeperAmount::One));
  game.run(R"lua(
    assert(story.items("my_mod:claw") == 1)
    assert(story.items_with_keeper("my_mod:claw") == 2)
  )lua");
}

TEST_CASE("a pack's item is found by its id, never by the number the engine gave it") {
  const TestPacks packs;
  const ItemStory game = storyWithItems(packs, itemsWithClaw(), true);
  game.run(R"lua(
    local ok, problem = pcall(story.give_item, 131, 1)
    assert(not ok and problem:find("no item has the number 131", 1, true), problem)
    ok, problem = pcall(story.items, "my_mod:none")
    assert(not ok and problem:find("no item has the id my_mod:none", 1, true), problem)
  )lua");
  CHECK(game.inventory->inventory().countOf(*game.inventory->items().handleOf(Claw)) == 0);

  const dwe::session::FieldItemPlacement placement{game.inventory};
  CHECK(placement.itemOf(StoryItem{std::string{Claw}}) == game.inventory->items().handleOf(Claw));
  CHECK(placement.itemOf(StoryItem{std::int64_t{39}}) == game.inventory->items().handleOf("steak"));
  CHECK_FALSE(placement.itemOf(StoryItem{std::int64_t{ClawNumber}}).has_value());
}

TEST_CASE("the story counts a key item the player page holds, which takes no bag slot") {
  const TestPacks packs;
  const ItemStory game = storyWithItems(packs, itemsWithFlute(), true);
  const auto flute = game.inventory->items().handleOf("blue_flute");
  REQUIRE(flute.has_value());
  const auto facts =
      dwe::session::fieldGuardFacts(*game.session, game.inventory, game.tools, *game.story);
  CHECK(facts.itemCount(115) == 0);

  game.run(R"lua(
    assert(story.items(115) == 0)
    story.give_item(115, 1)
    assert(not story.trigger(0))
    assert(story.items(115) == 1)
    assert(story.items_with_keeper("blue_flute") == 1)
  )lua");
  CHECK(game.inventory->inventory().countOf(*flute) == 0);
  CHECK(game.tools->box().held.contains("blue_flute"));
  CHECK(facts.itemCount(115) == 1);

  game.run("story.remove_item(115, 1) assert(story.items(115) == 0)");
  CHECK_FALSE(game.tools->holdsItem("blue_flute"));
}

TEST_CASE("a flute in the bag of an older save moves to the player page and still counts") {
  const TestPacks packs;
  const ItemStory game = storyWithItems(packs, itemsWithFlute(), true);
  game.inventory->inventory().add(*game.inventory->items().handleOf("blue_flute"), 1);
  game.run("assert(story.items(115) == 1)");
  CHECK(game.tools->takeFromBag());
  game.run("assert(story.items(115) == 1)");
}
