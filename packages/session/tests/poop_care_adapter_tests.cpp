#include <CoreYaml.hpp>
#include <GameSession.hpp>
#include <InventoryAdapter.hpp>
#include <ItemKeeper.hpp>
#include <ItemTable.hpp>
#include <PartnerEvents.hpp>
#include <PlayerToolsAdapter.hpp>
#include <PoopAdapter.hpp>
#include <PoopCareAdapter.hpp>
#include <SaveFile.hpp>

#include <doctest/doctest.h>

#include <algorithm>
#include <memory>
#include <string>
#include <string_view>
#include <tuple>
#include <utility>
#include <vector>

#include "adapter_fixture.hpp"
#include "packages/game/inventory/tests/fixture.hpp"
#include "session_fixture.hpp"

namespace {

namespace items = dwe::game::inventory::testing;
using dwe::game::partner::EventKind;
using dwe::game::partner::PartnerEvent;
using dwe::game::partner::Tile;
using dwe::session::CareNotice;
using dwe::session::GameSession;
using dwe::session::InventoryAdapter;
using dwe::session::InventoryAdapterDesc;
using dwe::session::ItemKeeper;
using dwe::session::ItemKeeperDesc;
using dwe::session::PlayerToolsAdapter;
using dwe::session::PlayerToolsDesc;
using dwe::session::PoopAdapter;
using dwe::session::PoopCareAdapter;
using dwe::session::PoopCareDesc;
using dwe::session::ScoopResult;
using dwe::session::SessionSystem;
using dwe::session::ThrowResult;
using dwe::session::testing::errorOf;
using dwe::session::testing::newGameWith;
using dwe::session::testing::TestPacks;

constexpr std::string_view Kit = "game:poop_kit";
constexpr std::string_view CareMap = "twna01";
constexpr std::int32_t CarePileSize = 8;

// The made-up items, with the kit and the first level's prize items.
dwe::assets::ItemTable careItems() {
  const dwe::assets::ItemTable fixture = items::fixtureItems();
  std::vector<dwe::assets::ItemEntry> entries{std::from_range, fixture.entries()};
  std::int32_t index = std::ranges::max(entries, {}, &dwe::assets::ItemEntry::index).index + 1;
  for (const std::string_view id :
       {Kit, std::string_view{"sup_recovery"}, std::string_view{"large_mp"},
        std::string_view{"omnipotent"}, std::string_view{"sirloin"}, std::string_view{"meat"}}) {
    if (fixture.find(id) != nullptr) {
      continue;
    }
    entries.push_back({.id = std::string{id},
                       .index = index++,
                       .originalIndex = false,
                       .value = 100,
                       .meritValue = 0,
                       .sortingValue = 1,
                       .itemColor = 0,
                       .droppable = id == Kit ? 0 : 1});
  }
  return dwe::assets::ItemTable{std::move(entries)};
}

struct Care {
  std::unique_ptr<GameSession> session{};
  InventoryAdapter* inventory = nullptr;
  PoopAdapter* poop = nullptr;
  PoopCareAdapter* care = nullptr;
  PlayerToolsAdapter* tools = nullptr;
};

Care playCare(const TestPacks& packs, bool withCare = true, bool enabled = true,
              bool withTools = false) {
  auto inventory =
      std::make_unique<InventoryAdapter>(InventoryAdapterDesc{.files = &packs.files(),
                                                              .items = careItems(),
                                                              .effects = items::fixtureEffects(),
                                                              .evolution = nullptr});
  auto keeper = std::make_unique<ItemKeeper>(
      ItemKeeperDesc{.files = &packs.files(), .inventory = inventory.get()});
  auto poop = std::make_unique<PoopAdapter>();
  Care played{.inventory = inventory.get(), .poop = poop.get()};
  std::vector<std::unique_ptr<SessionSystem>> systems;
  std::unique_ptr<PlayerToolsAdapter> tools;
  if (withTools) {
    tools = std::make_unique<PlayerToolsAdapter>(
        PlayerToolsDesc{.inventory = inventory.get(), .story = nullptr});
    tools->setOption("poop_cleanup", enabled);
    played.tools = tools.get();
  }
  if (withCare) {
    auto care = std::make_unique<PoopCareAdapter>(PoopCareDesc{.inventory = inventory.get(),
                                                               .keeper = keeper.get(),
                                                               .poop = poop.get(),
                                                               .tools = played.tools});
    care->setEnabled(enabled);
    played.care = care.get();
    systems.push_back(std::move(care));
  }
  if (tools) {
    systems.insert(systems.begin(), std::move(tools));
  }
  systems.insert(systems.begin(), std::move(poop));
  systems.insert(systems.begin(), std::move(keeper));
  systems.insert(systems.begin(), std::move(inventory));
  played.session = newGameWith(packs, std::move(systems));
  return played;
}

std::int32_t held(const Care& care, std::string_view item) {
  const auto handle = care.inventory->items().handleOf(item);
  REQUIRE(handle);
  return care.inventory->inventory().totalOf(*handle);
}

// The partner leaves a pile at `tile`'s row below, as the field places it (facing 0).
Tile leavePile(Care& care, std::int32_t x) {
  const PartnerEvent pooped{.kind = EventKind::PoopedOnGround, .value = CarePileSize};
  care.poop->routePartnerEvent(*care.session, pooped);
  if (care.care != nullptr) {
    care.care->routePartnerEvent(*care.session, pooped);
  }
  const auto placed = care.poop->store().placePending(*care.session, CareMap, {.x = x, .y = 10}, 0);
  REQUIRE(placed);
  if (care.care != nullptr) {
    care.care->cleanup().noteDropped(*care.session, CareMap, *placed);
  }
  return *placed;
}

// A new day begins: the carer counts the day that ended.
void endDay(Care& care) {
  care.care->routePartnerEvent(*care.session, {.kind = EventKind::NewDay, .value = 1});
}

bool told(const std::vector<CareNotice>& notices, CareNotice::Kind kind, std::string_view id = {}) {
  return std::ranges::any_of(notices, [&](const CareNotice& notice) {
    return notice.kind == kind && (id.empty() || notice.id == id);
  });
}

dwe::game::save::SaveFile saveAndReread(const Care& care) {
  auto file = care.session->saves().saveFile();
  REQUIRE_MESSAGE(file.has_value(), errorOf(file));
  const auto text = dwe::game::save::writeSaveFile(*file);
  REQUIRE(text);
  auto reread = dwe::game::save::parseSaveFile(*text);
  REQUIRE(reread);
  return std::move(*reread);
}

// The save as written before achievements kept their rewards' paid flag.
dwe::game::save::SaveFile withoutRewarded(dwe::game::save::SaveFile file) {
  dwe::core::YamlNode& state = file.sections.at("poop_care").state;
  dwe::core::YamlNode older = dwe::core::YamlNode::mapping();
  for (const dwe::core::YamlEntry& entry : state.entries()) {
    if (entry.key != "rewarded") {
      older.set(entry.key, entry.value);
    }
  }
  state = std::move(older);
  return file;
}

} // namespace

TEST_CASE("the first pile on the ground brings the bag and scoop, once") {
  const TestPacks packs;
  Care care = playCare(packs);
  REQUIRE(care.care->active());
  CHECK_FALSE(care.care->gifts().hasKit());
  leavePile(care, 0);
  CHECK(care.care->gifts().hasKit());
  CHECK(told(care.care->rewards().takeNotices(), CareNotice::Kind::Kit));
  leavePile(care, 2);
  CHECK(held(care, Kit) == 1);
  CHECK(care.care->rewards().takeNotices().empty());
}

TEST_CASE("with the tool box the kit goes to the player page's tool slot, not the bag") {
  const TestPacks packs;
  Care care = playCare(packs, true, true, true);
  CHECK_FALSE(care.care->gifts().hasKit());
  leavePile(care, 0);
  CHECK(care.care->gifts().hasKit());
  CHECK(held(care, Kit) == 0);
  CHECK(care.tools->box().held.contains("poop_kit"));
  CHECK(told(care.care->rewards().takeNotices(), CareNotice::Kind::Kit));
  CHECK_FALSE(care.care->gifts().sellsInShop(Kit));
  const auto slots = care.tools->slots();
  REQUIRE(slots.size() == 3);
  CHECK(slots[2].rule->id == "poop_kit");
  CHECK(slots[2].owned);
}

TEST_CASE("a kit bought or given into the bag moves to the tool box") {
  const TestPacks packs;
  Care care = playCare(packs, true, true, true);
  const auto kit = care.inventory->items().handleOf(Kit);
  REQUIRE(kit);
  care.inventory->inventory().add(*kit, 1);
  CHECK(care.tools->takeFromBag());
  CHECK(held(care, Kit) == 0);
  CHECK(care.care->gifts().hasKit());
  CHECK_FALSE(care.tools->takeFromBag());
}

TEST_CASE("a save with the kit in the bag loads with it in the tool slot") {
  const TestPacks packs;
  Care saving = playCare(packs);
  leavePile(saving, 0);
  REQUIRE(held(saving, Kit) == 1);
  const auto reread = saveAndReread(saving);
  CHECK_FALSE(reread.sections.contains("player_tools"));

  Care loading = playCare(packs, true, true, true);
  const auto read = loading.session->saves().loadFile(reread);
  REQUIRE_MESSAGE(read.has_value(), errorOf(read));
  CHECK(held(loading, Kit) == 0);
  CHECK(loading.tools->box().held.contains("poop_kit"));
  CHECK(loading.care->gifts().hasKit());
  CHECK(loading.care->record().kitGiven);

  auto again = loading.session->saves().saveFile();
  REQUIRE_MESSAGE(again.has_value(), errorOf(again));
  REQUIRE(again->sections.contains("player_tools"));
  Care reloading = playCare(packs, true, true, true);
  REQUIRE(reloading.session->saves().loadFile(*again).has_value());
  CHECK(reloading.tools->box() == loading.tools->box());
}

TEST_CASE("the shops sell the kit only while the cleanup is on and the bag lacks it") {
  const TestPacks packs;
  Care care = playCare(packs);
  CHECK(care.care->gifts().sellsInShop(Kit));
  CHECK_FALSE(care.care->gifts().sellsInShop("tonic"));
  leavePile(care, 0);
  CHECK_FALSE(care.care->gifts().sellsInShop(Kit));
  Care off = playCare(packs, true, false);
  CHECK_FALSE(off.care->gifts().sellsInShop(Kit));
}

TEST_CASE("scooping takes the pile off the ground into the bag, five at most") {
  const TestPacks packs;
  Care care = playCare(packs);
  const Tile first = leavePile(care, 0);
  std::ignore = care.care->rewards().takeNotices();
  CHECK(care.care->cleanup().scoopable(CareMap, first));
  CHECK(care.care->cleanup().scoop(*care.session, CareMap, first) == ScoopResult::Scooped);
  CHECK(care.poop->store().onMap(CareMap).empty());
  CHECK(care.care->record().bag == 1);
  CHECK(care.care->record().score == 15);
  const auto notices = care.care->rewards().takeNotices();
  CHECK(told(notices, CareNotice::Kind::Points));
  CHECK(told(notices, CareNotice::Kind::Achievement, "first_scoop"));
  const auto unlocked =
      std::ranges::find(notices, CareNotice::Kind::Achievement, &CareNotice::kind);
  REQUIRE(unlocked != notices.end());
  CHECK(unlocked->bits == 50);
  CHECK(care.care->cleanup().scoop(*care.session, CareMap, first) == ScoopResult::NoPile);

  for (std::int32_t pile = 1; pile < 5; ++pile) {
    REQUIRE(care.care->cleanup().scoop(*care.session, CareMap, leavePile(care, pile * 2)) ==
            ScoopResult::Scooped);
  }
  const Tile sixth = leavePile(care, 20);
  CHECK(care.care->cleanup().scoop(*care.session, CareMap, sixth) == ScoopResult::BagFull);
  CHECK(care.poop->store().onMap(CareMap).size() == 1);
}

TEST_CASE("a bin empties the bag for points; the level's prize and happiness come once") {
  const TestPacks packs;
  Care care = playCare(packs);
  for (std::int32_t pile = 0; pile < 5; ++pile) {
    REQUIRE(care.care->cleanup().scoop(*care.session, CareMap, leavePile(care, pile * 2)) ==
            ScoopResult::Scooped);
  }
  CHECK(care.care->record().score == 75);
  const std::int32_t happiness = care.session->partner().state().mood.happiness;
  const std::int32_t money = care.inventory->inventory().money();
  std::ignore = care.care->rewards().takeNotices();
  CHECK(care.care->cleanup().throwAway(*care.session, "city_toilet") == ThrowResult::Thrown);
  CHECK(care.care->record().score == 115);
  CHECK(care.care->record().bag == 0);
  const auto notices = care.care->rewards().takeNotices();
  CHECK(told(notices, CareNotice::Kind::Achievement, "full_bag"));
  CHECK(told(notices, CareNotice::Kind::Level, "apprentice"));
  CHECK(held(care, "sup_recovery") == 2);
  CHECK(held(care, "sirloin") == 3);
  CHECK(care.session->partner().state().mood.happiness == happiness + 5 + 2);
  CHECK(care.inventory->inventory().money() == money + 50);
  CHECK(care.care->cleanup().throwAway(*care.session, "city_toilet") == ThrowResult::Empty);
}

TEST_CASE("the day's end costs the piles left on the ground") {
  const TestPacks packs;
  Care care = playCare(packs);
  REQUIRE(care.care->cleanup().scoop(*care.session, CareMap, leavePile(care, 0)) ==
          ScoopResult::Scooped);
  leavePile(care, 4);
  leavePile(care, 8);
  endDay(care);
  CHECK(care.care->record().score == 5);
  CHECK(care.care->record().cleanStreak == 0);
  care.poop->store().remove(CareMap, {.x = 4, .y = 9});
  care.poop->store().remove(CareMap, {.x = 8, .y = 9});
  endDay(care);
  CHECK(care.care->record().score == 5);
  CHECK(care.care->record().achievements.contains("spotless_day"));
}

TEST_CASE("the carer record goes in the save; an older save starts at zero") {
  const TestPacks packs;
  Care saving = playCare(packs);
  saving.care->cleanup().setCityBins({"city_toilet"});
  REQUIRE(saving.care->cleanup().scoop(*saving.session, CareMap, leavePile(saving, 0)) ==
          ScoopResult::Scooped);
  REQUIRE(saving.care->cleanup().throwAway(*saving.session, "city_toilet") == ThrowResult::Thrown);
  leavePile(saving, 4);
  auto reread = saveAndReread(saving);
  REQUIRE(reread.sections.contains("poop_care"));

  Care loading = playCare(packs);
  const auto read = loading.session->saves().loadFile(reread);
  REQUIRE_MESSAGE(read.has_value(), errorOf(read));
  CHECK(loading.care->record() == saving.care->record());
  CHECK(loading.care->record().piles.size() == 1);
  CHECK(loading.care->record().cityThrows == 1);

  auto section = dwe::core::emitYaml(reread.sections.at("poop_care").state);
  REQUIRE_MESSAGE(section.has_value(), errorOf(section));
  const std::size_t throws = section->find("city_throws");
  REQUIRE(throws != std::string::npos);
  section->erase(throws, section->find('\n', throws) - throws + 1);
  auto withoutThrows = dwe::core::parseYaml(*section);
  REQUIRE_MESSAGE(withoutThrows.has_value(), errorOf(withoutThrows));
  auto earlierFile = reread;
  earlierFile.sections.at("poop_care").state = std::move(*withoutThrows);
  Care earlier = playCare(packs);
  REQUIRE(earlier.session->saves().loadFile(earlierFile).has_value());
  CHECK(earlier.care->record().cityThrows == 0);
  CHECK(earlier.care->record().binsUsed.contains("city_toilet"));

  reread.sections.erase("poop_care");
  Care older = playCare(packs);
  REQUIRE(older.session->saves().loadFile(reread).has_value());
  CHECK(older.care->record().score == 0);
  CHECK(older.care->record().bag == 0);
  CHECK(older.care->record().achievements.empty());
  CHECK_FALSE(older.care->record().wholeDay);
}

TEST_CASE("achievements held without their rewards get them once on load") {
  const TestPacks packs;
  Care saving = playCare(packs);
  REQUIRE(saving.care->cleanup().scoop(*saving.session, CareMap, leavePile(saving, 0)) ==
          ScoopResult::Scooped);
  REQUIRE(saving.care->record().achievements.contains("first_scoop"));
  CHECK(saving.care->record().rewarded.contains("first_scoop"));
  const std::int32_t money = saving.inventory->inventory().money();
  const auto older = withoutRewarded(saveAndReread(saving));

  Care loading = playCare(packs);
  REQUIRE(loading.session->saves().loadFile(older).has_value());
  CHECK(loading.inventory->inventory().money() == money + 50);
  CHECK(loading.care->record().rewarded.contains("first_scoop"));
  CHECK(told(loading.care->rewards().takeNotices(), CareNotice::Kind::Achievement, "first_scoop"));

  const auto reread = saveAndReread(loading);
  Care reloading = playCare(packs);
  REQUIRE(reloading.session->saves().loadFile(reread).has_value());
  CHECK(reloading.inventory->inventory().money() == money + 50);
  CHECK(reloading.care->record() == loading.care->record());
  CHECK(reloading.care->rewards().takeNotices().empty());

  Care off = playCare(packs, true, false);
  REQUIRE(off.session->saves().loadFile(older).has_value());
  CHECK(off.inventory->inventory().money() == money);
  CHECK(off.care->record().rewarded.empty());
}

TEST_CASE("off, the game is the original's: the same care gives the same game") {
  const TestPacks packs;
  const auto run = [&](bool withCare, bool enabled) {
    Care care = playCare(packs, withCare, enabled);
    for (std::int32_t pile = 0; pile < 4; ++pile) {
      leavePile(care, pile * 3);
      if (care.care != nullptr) {
        CHECK(care.care->cleanup().scoop(*care.session, CareMap, {.x = pile * 3, .y = 9}) ==
              ScoopResult::Off);
        CHECK(care.care->cleanup().throwAway(*care.session, "city_toilet") == ThrowResult::Off);
      }
    }
    if (care.care != nullptr) {
      endDay(care);
      CHECK(care.care->rewards().takeNotices().empty());
      CHECK(care.care->record().score == 0);
    }
    auto file = care.session->saves().saveFile();
    REQUIRE(file);
    file->sections.erase("poop_care");
    auto text = dwe::game::save::writeSaveFile(*file);
    REQUIRE(text);
    return *text;
  };
  CHECK(run(true, false) == run(false, false));
}
