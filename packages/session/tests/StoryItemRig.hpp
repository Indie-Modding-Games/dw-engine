#pragma once

#include <GameSession.hpp>
#include <InventoryAdapter.hpp>
#include <ItemKeeper.hpp>
#include <ItemTable.hpp>
#include <PlayerToolsAdapter.hpp>
#include <ScriptVm.hpp>
#include <StoryAdapter.hpp>
#include <StoryGameOrders.hpp>

#include <doctest/doctest.h>

#include <memory>
#include <string_view>
#include <utility>

#include "AdapterRig.hpp"
#include "adapter_fixture.hpp"

// A new game with the bag, the item keeper and the story's orders, for the tests of the story's
// item orders and reads.
namespace dwe::session::testing::story_item_rig {

struct ItemStory {
  std::unique_ptr<GameSession> session;
  InventoryAdapter* inventory = nullptr;
  ItemKeeper* keeper = nullptr;
  StoryAdapter* story = nullptr;
  PlayerToolsAdapter* tools = nullptr;

  // Runs Lua in the story's VM; the test fails with its error.
  void run(std::string_view code) const {
    REQUIRE(story->vm() != nullptr);
    const auto ran = story->vm()->runString(code, "story item test");
    REQUIRE_MESSAGE(ran.has_value(), errorOf(ran));
  }
};

// The story's orders see the keeper and the player's tools when `attached`.
inline ItemStory storyWithItems(const TestPacks& packs, assets::ItemTable items, bool attached) {
  const game::evolution::testing::TableFixture forms;
  auto evolution = evolutionAdapter(packs, forms);
  auto inventory = fixtureInventory(packs, evolution.get(), std::move(items));
  auto keeper = std::make_unique<ItemKeeper>(
      ItemKeeperDesc{.files = &packs.files(), .inventory = inventory.get()});
  auto story = std::make_unique<StoryAdapter>(StoryAdapterDesc{.files = &packs.files()});
  auto orders = std::make_unique<StoryGameOrders>(StoryGameOrdersDesc{
      .files = &packs.files(), .story = story.get(), .inventory = inventory.get()});
  auto tools = std::make_unique<PlayerToolsAdapter>(
      PlayerToolsDesc{.inventory = inventory.get(), .story = story.get()});
  if (attached) {
    orders->attachItemPlaces(keeper.get(), tools.get());
  }
  ItemStory made{.session = nullptr,
                 .inventory = inventory.get(),
                 .keeper = keeper.get(),
                 .story = story.get(),
                 .tools = tools.get()};
  made.session =
      newGameWith(packs, systemsOf(std::move(evolution), std::move(inventory), std::move(keeper),
                                   std::move(story), std::move(orders), std::move(tools)));
  return made;
}

} // namespace dwe::session::testing::story_item_rig
