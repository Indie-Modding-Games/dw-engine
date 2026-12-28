#include <Inventory.hpp>
#include <InventoryAdapter.hpp>
#include <ItemKeeper.hpp>
#include <ItemTable.hpp>
#include <PlayerToolsAdapter.hpp>
#include <Ruleset.hpp>
#include <StoryAdapter.hpp>
#include <StoryKeyItems.hpp>

#include <doctest/doctest.h>

#include <algorithm>
#include <cstdint>
#include <format>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "StoryItemRig.hpp"
#include "adapter_fixture.hpp"
#include "packages/game/inventory/tests/fixture.hpp"
#include "session_fixture.hpp"

namespace {

namespace items = dwe::game::inventory::testing;
using dwe::assets::ItemEntry;
using dwe::assets::ItemTable;
using dwe::session::KeeperAmount;
using dwe::session::KeeperSide;
using dwe::session::StoryKeyItems;
using dwe::session::testing::errorOf;
using dwe::session::testing::TestPacks;
using dwe::session::testing::story_item_rig::ItemStory;
using dwe::session::testing::story_item_rig::storyWithItems;

// The game pack's rules/original/story_items.yaml.
constexpr std::int32_t BagsFound = 21;
constexpr std::int32_t SmallBagTrigger = 47;
constexpr std::int32_t BigBagTrigger = 48;
constexpr std::int32_t FluteAfter = 210;
constexpr std::int32_t TabletAfter = 135;
constexpr std::int32_t TabletUntil = 248;
constexpr std::string_view Flute = "blue_flute";
constexpr std::string_view Tablet = "leomonstone";

ItemTable itemsWithKeys() {
  const auto fixture = items::fixtureItems().entries();
  std::vector<ItemEntry> entries{fixture.begin(), fixture.end()};
  const std::vector<std::pair<std::string_view, std::int32_t>> keys{{Flute, 115}, {Tablet, 118}};
  for (const auto& [id, number] : keys) {
    std::erase_if(entries, [&](const ItemEntry& entry) { return entry.index == number; });
    entries.push_back({.id = std::string{id}, .index = number, .droppable = 0});
  }
  return ItemTable{std::move(entries)};
}

// A guest in a host's world: the shared story moves on, but the scripts that give the items ran in
// another player's game.
struct Guest {
  TestPacks packs;
  ItemStory game = storyWithItems(packs, itemsWithKeys(), true);
  StoryKeyItems system{{.story = game.story,
                        .inventory = game.inventory,
                        .tools = game.tools,
                        .keeper = game.keeper}};

  Guest() {
    const auto rules = dwe::ruleset::loadRuleset(packs.files(), "original");
    REQUIRE_MESSAGE(rules.has_value(), errorOf(rules));
    REQUIRE(system.readRules(*rules).has_value());
  }

  void trigger(std::int32_t number) {
    REQUIRE(game.story->state().setTrigger(number, true).has_value());
  }
  void bagsFound(std::int32_t count) {
    REQUIRE(game.story->state().setVariable(BagsFound, count).has_value());
  }
  void tick() { system.tick(*game.session, {}); }

  [[nodiscard]] bool has(std::int32_t number) const {
    return game.story->state().trigger(number).value_or(false);
  }
  [[nodiscard]] std::int32_t slots() const { return game.inventory->inventory().state().slotCount; }
  [[nodiscard]] dwe::assets::ItemHandle item(std::string_view id) const {
    const auto handle = game.inventory->items().handleOf(id);
    REQUIRE(handle.has_value());
    return *handle;
  }
  [[nodiscard]] std::int32_t inBag(std::string_view id) const {
    return game.inventory->inventory().totalOf(item(id));
  }
};

dwe::core::Result<dwe::session::StoryItemRules> rulesOf(std::string_view yaml) {
  auto node = dwe::core::parseYaml(yaml);
  REQUIRE(node.has_value());
  return dwe::session::readStoryItemRules({.name = "story_items",
                                           .owner = "original",
                                           .file = "story_items.yaml",
                                           .node = std::move(*node)});
}

} // namespace

TEST_CASE("a bag another player found makes everybody's bag bigger") {
  Guest guest;
  guest.tick();
  const std::int32_t first = guest.slots();
  CHECK_FALSE(guest.has(SmallBagTrigger));

  guest.bagsFound(1);
  guest.tick();
  CHECK(first < 20);
  CHECK(guest.slots() == 20);
  CHECK(guest.has(SmallBagTrigger));
  CHECK_FALSE(guest.has(BigBagTrigger));

  guest.bagsFound(4);
  guest.tick();
  CHECK(guest.slots() == 20);

  guest.bagsFound(5);
  guest.tick();
  CHECK(guest.slots() == 30);
  CHECK(guest.has(BigBagTrigger));
}

TEST_CASE("a guest back in its own story keeps the bag it got at the host's") {
  Guest guest;
  guest.trigger(BigBagTrigger);
  guest.bagsFound(1);
  REQUIRE(guest.game.inventory->inventory().setSlotCount(20).has_value());
  guest.tick();
  CHECK(guest.slots() == 30);
}

TEST_CASE("a key item another player was given comes to everybody once") {
  Guest guest;
  guest.tick();
  CHECK_FALSE(guest.game.tools->holdsItem(Flute));
  CHECK(guest.inBag(Tablet) == 0);

  guest.trigger(FluteAfter);
  guest.trigger(TabletAfter);
  guest.tick();
  guest.tick();
  CHECK(guest.game.tools->holdsItem(Flute));
  CHECK(guest.inBag(Flute) == 0);
  CHECK(guest.inBag(Tablet) == 1);
}

TEST_CASE("a key item left with the item keeper is not given again") {
  Guest guest;
  guest.trigger(TabletAfter);
  guest.tick();
  const auto tablet = guest.item(Tablet);
  const auto rows = guest.game.keeper->store().bagRows();
  const auto row =
      std::ranges::find_if(rows, [&](const auto& found) { return found && found->item == tablet; });
  REQUIRE(row != rows.end());
  REQUIRE(guest.game.keeper->store().move(KeeperSide::Bag, **row, KeeperAmount::One));
  guest.tick();
  CHECK(guest.inBag(Tablet) == 0);
}

TEST_CASE("a key item waits for room in a full bag and leaves once the story takes it back") {
  Guest guest;
  dwe::game::inventory::Inventory& bag = guest.game.inventory->inventory();
  std::int32_t filler = 0;
  while (bag.add(items::filler(filler), 1).taken()) {
    ++filler;
  }
  guest.trigger(TabletAfter);
  guest.tick();
  CHECK(guest.inBag(Tablet) == 0);

  bag.remove(items::filler(0), 1);
  guest.tick();
  CHECK(guest.inBag(Tablet) == 1);

  guest.trigger(TabletUntil);
  guest.tick();
  guest.tick();
  CHECK(guest.inBag(Tablet) == 0);
}

TEST_CASE("the story's items name what is wrong with their section") {
  const auto fine = rulesOf("bags: []\nitems:\n  - {item: gear, after: 270, until: 350}\n");
  REQUIRE_MESSAGE(fine.has_value(), errorOf(fine));
  CHECK(fine->items ==
        std::vector<dwe::session::StoryKeyItem>{{.item = "gear", .after = 270, .until = 350}});
  CHECK_FALSE(rulesOf("items: []\n").has_value());
  CHECK_FALSE(rulesOf("bags: []\nitems: [{item: gear}]\n").has_value());
  CHECK_FALSE(rulesOf("bags: [{variable: 21, from: one, slots: 20, trigger: 47}]\nitems: []\n")
                  .has_value());
}
