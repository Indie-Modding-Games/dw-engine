#include <CoreYaml.hpp>
#include <DailyPickups.hpp>
#include <GameSession.hpp>
#include <MapDocument.hpp>
#include <Ruleset.hpp>
#include <SaveFile.hpp>

#include <doctest/doctest.h>

#include <memory>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "adapter_fixture.hpp"
#include "session_fixture.hpp"

using dwe::assets::CollisionCell;
using dwe::session::DailyPickupRules;
using dwe::session::DailyPickups;
using dwe::session::readDailyPickupRules;

namespace {

dwe::ruleset::Section pickupsSectionOf(std::string_view text) {
  auto node = dwe::core::parseYaml(text);
  REQUIRE(node.has_value());
  return {.name = "daily_pickups",
          .owner = "test",
          .file = "daily_pickups.yaml",
          .node = std::move(*node)};
}

struct PickupsPlayed {
  std::unique_ptr<dwe::session::GameSession> session;
  DailyPickups* daily = nullptr;
};

PickupsPlayed playPickups(const dwe::session::testing::TestPacks& packs) {
  auto made = std::make_unique<DailyPickups>();
  DailyPickups* daily = made.get();
  std::vector<std::unique_ptr<dwe::session::SessionSystem>> systems;
  systems.push_back(std::move(made));
  return {.session = dwe::session::testing::newGameWith(packs, std::move(systems)), .daily = daily};
}

} // namespace

TEST_CASE("daily pickups read the switch and a pack's spots") {
  const auto rules = readDailyPickupRules(pickupsSectionOf(R"(once_per_day: true
maps:
  forest01:
    - { cell: [12, 7], item: some_item }
)"));
  REQUIRE(rules.has_value());
  CHECK(rules->oncePerDay);
  REQUIRE(rules->maps.at("forest01").size() == 1);
  CHECK(rules->maps.at("forest01")[0].cell == CollisionCell{.column = 12, .row = 7});
  CHECK(rules->maps.at("forest01")[0].item == "some_item");
  CHECK_FALSE(readDailyPickupRules(pickupsSectionOf("maps: {}\n")).has_value());
}

TEST_CASE("a daily spot taken stays empty for the rest of the day and gives again the next") {
  DailyPickups daily;
  const CollisionCell cell{.column = 3, .row = 4};
  daily.setRules(DailyPickupRules{.oncePerDay = true, .maps = {}});
  daily.setDay(10);
  static_cast<void>(daily.newLoad("map"));
  daily.laid(cell, true);
  daily.taken("map", cell);
  CHECK(daily.takenToday("map", cell));
  CHECK_FALSE(daily.takenToday("other", cell));
  daily.setDay(11);
  CHECK_FALSE(daily.takenToday("map", cell));
}

TEST_CASE("without the switch a script's item comes back on every load, as the original's") {
  DailyPickups daily;
  const CollisionCell cell{.column = 3, .row = 4};
  daily.setDay(10);
  daily.laid(cell, true);
  daily.taken("map", cell);
  CHECK_FALSE(daily.takenToday("map", cell));
  daily.setRules(DailyPickupRules{.oncePerDay = false, .maps = {}});
  static_cast<void>(daily.newLoad("map"));
  daily.laid(cell, true);
  daily.taken("map", cell);
  CHECK_FALSE(daily.takenToday("map", cell));
}

TEST_CASE("a script's daily item stays taken for the day without the switch too") {
  DailyPickups daily;
  const CollisionCell cell{.column = 5, .row = 6};
  daily.setDay(3);
  static_cast<void>(daily.newLoad("map"));
  daily.laid(cell, true, true);
  daily.taken("map", cell);
  CHECK(daily.takenToday("map", cell, true));
  CHECK_FALSE(daily.takenToday("map", cell));
  daily.setDay(4);
  CHECK_FALSE(daily.takenToday("map", cell, true));
}

TEST_CASE(
    "the base rules take a ground item once a day, kept in the save; older saves free every spot") {
  const dwe::session::testing::TestPacks packs;
  const CollisionCell cell{.column = 7, .row = 2};
  PickupsPlayed saved = playPickups(packs);
  static_cast<void>(saved.daily->newLoad("map"));
  saved.daily->laid(cell, true);
  saved.daily->taken("map", cell);
  REQUIRE(saved.daily->takenToday("map", cell));
  const auto file = saved.session->saves().saveFile();
  REQUIRE_MESSAGE(file.has_value(), dwe::session::testing::errorOf(file));
  REQUIRE(file->sections.contains(std::string{dwe::session::DailyPickupsSave}));

  PickupsPlayed loaded = playPickups(packs);
  REQUIRE(loaded.session->saves().loadFile(*file).has_value());
  CHECK(loaded.daily->takenToday("map", cell));

  auto older = *file;
  older.sections.erase(std::string{dwe::session::DailyPickupsSave});
  REQUIRE(loaded.session->saves().loadFile(older).has_value());
  CHECK_FALSE(loaded.daily->takenToday("map", cell));
}
