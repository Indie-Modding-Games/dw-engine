#include <set>

#include "WorldMapFixture.hpp"
#include "world_map/WorldMapMarks.hpp"
#include "world_map/WorldMapScene.hpp"
#include "world_map/WorldMapSkin.hpp"
#include "world_map/WorldMapTold.hpp"

using namespace dwe::app;
using namespace dwe::app::test;
using dwe::game::world_chart::Box;

TEST_CASE("the skin's report gives five colours, two looks and the names' size") {
  const auto skin = worldMapSkinOf("ffe45cff 171d33ff fff1bfff 3a2a1cff 1b46b057 0.88 1.05 1.08");
  REQUIRE(skin.has_value());
  CHECK(skin->look.accent.r == 1.0F);
  CHECK(skin->look.sea.a == doctest::Approx(0.341).epsilon(0.01));
  CHECK(skin->look.saturation == doctest::Approx(0.88));
  CHECK(skin->textSize == doctest::Approx(1.08));
  CHECK_FALSE(worldMapSkinOf("").has_value());
  CHECK_FALSE(worldMapSkinOf("ffe45c 171d33ff fff1bfff 3a2a1cff 1b46b057 1 1 1").has_value());
  CHECK_FALSE(worldMapSkinOf("ffe45cff 171d33ff fff1bfff 3a2a1cff 1b46b057 1 1 big").has_value());
}

TEST_CASE("what the player does not know has no name, only whether he can go there") {
  OpenMap map;
  const auto& visit = map.tour.visit();
  const WorldMapTold here = worldMapTold(visit, "native_forest");
  CHECK_FALSE(here.key.empty());
  CHECK(here.note == "some");
  CHECK(here.done == 3);
  const WorldMapTold beside = worldMapTold(visit, "kunemon_bed");
  CHECK(beside.key.empty());
  CHECK(beside.note == "next");
  CHECK(worldMapTold(visit, "betl01").note == "unvisited");
  CHECK(worldMapTold(visit, "beetle_land").note == "unknown");
  const WorldMapTold city = worldMapTold(visit, "twna");
  CHECK(city.note == "plain");
  CHECK(city.services.size() == 5);
}

TEST_CASE("the card tells of the chosen place and its exits") {
  OpenMap map;
  CHECK(valueOf<std::string>(worldMapCard(map.scene()), "world_map.card") == "none");
  map.tour.browser().choose("mayo01");
  const auto card = worldMapCard(map.scene());
  CHECK(valueOf<std::string>(card, "world_map.card") == "place");
  CHECK(valueOf<std::string>(card, "world_map.card_goal") == "none");
  CHECK(valueOf<double>(card, "world_map.card_player") == -1.0);
  const auto ways = static_cast<int>(valueOf<double>(card, "world_map.ways"));
  CHECK(ways == 4);
  int known = 0;
  for (int row = 0; row < ways; ++row) {
    const std::string way = "world_map.way." + std::to_string(row);
    known += valueOf<std::string>(card, way + ".name").empty() ? 0 : 1;
    CHECK(valueOf<std::string>(card, way + ".kind") == "walk");
  }
  CHECK(known == 1);
  map.tour.browser().choose("file_city");
  CHECK(valueOf<std::string>(worldMapCard(map.scene()), "world_map.card_goal") == "set");
  CHECK(valueOf<bool>(worldMapCard(map.scene()), "world_map.card_enter"));
}

TEST_CASE("the panels list each filter with how many places have it") {
  OpenMap map;
  const auto panels = worldMapPanels(map.scene());
  CHECK(valueOf<double>(panels, "world_map.filters") == 13.0);
  CHECK(valueOf<std::string>(panels, "world_map.filter.0.id") == "shop");
  CHECK(valueOf<double>(panels, "world_map.filter.0.count") == 1.0);
  CHECK(valueOf<double>(panels, "world_map.filter.12.count") == 5.0);
  CHECK_FALSE(valueOf<bool>(panels, "world_map.route"));
}

TEST_CASE("the others stand on their spots, beside who is there already") {
  OpenMap map;
  map.friends.set({{.label = {}, .mapId = "mayo01", .id = 1, .canGo = true, .partner = "gabumon"},
                   {.label = {}, .mapId = "twna01", .id = 2},
                   {.label = {}, .mapId = "nowhere", .id = 3}});
  map.friends.place(map.chart, map.tour.visit().here);
  WorldMapMarks marks;
  const auto settings = marks.settings(map.scene());
  CHECK(valueOf<bool>(settings, "world_map.player.0.shown"));
  CHECK(valueOf<double>(settings, "world_map.player.0.left") !=
        valueOf<double>(settings, "world_map.me_x"));
  CHECK_FALSE(valueOf<bool>(settings, "world_map.player.2.shown"));
  CHECK(map.friends.rowAt("mayo01") == 0);
  map.friends.pick(std::nullopt);
  map.friends.pick(std::nullopt);
  CHECK(map.friends.picked() == 1);
  map.friends.pick(std::nullopt);
  CHECK(map.friends.picked() == 0);
  map.friends.pick(2);
  CHECK_FALSE(map.friends.picked().has_value());
}

TEST_CASE("the player's plate goes over his mark, or beside it when a panel is there") {
  OpenMap map;
  const auto over = worldMapPlateSpot(map.scene(), worldMapOwnPlate(map.scene()));
  REQUIRE(over.has_value());
  const auto& view = map.tour.browser().view();
  const glm::vec2 corner = *over + view.toScreen({0.0F, 0.0F});
  map.plateRoom.panels = {{.min = corner, .max = corner + map.plateRoom.size}};
  const auto beside = worldMapPlateSpot(map.scene(), worldMapOwnPlate(map.scene()));
  REQUIRE(beside.has_value());
  CHECK(*beside != *over);
  WorldMapMarks marks;
  CHECK(valueOf<double>(marks.settings(map.scene()), "world_map.me_plate_x") ==
        doctest::Approx(beside->x));
  map.plateRoom.panels = {{.min = {0.0F, 0.0F}, .max = view.frame.screen().size}};
  CHECK_FALSE(worldMapPlateSpot(map.scene(), worldMapOwnPlate(map.scene())).has_value());
  CHECK_FALSE(valueOf<bool>(marks.settings(map.scene()), "world_map.me_plate"));
}

TEST_CASE("the pointed point's plate keeps clear of the panels and of its own card") {
  OpenMap map;
  auto& browser = map.tour.browser();
  browser.step({0.0F, -1.0F});
  WorldMapMarks marks;
  const auto corner = [&]() {
    const auto told = marks.settings(map.scene());
    REQUIRE(valueOf<bool>(told, "world_map.plate"));
    return glm::vec2{valueOf<double>(told, "world_map.plate_x"),
                     valueOf<double>(told, "world_map.plate_y")};
  };
  const glm::vec2 first = corner();
  const glm::vec2 origin = browser.view().toScreen({0.0F, 0.0F});
  const Box panel{.min = origin + first, .max = origin + first + map.plateRoom.toldSize};
  map.plateRoom.panels = {panel};
  const glm::vec2 second = origin + corner();
  CHECK_FALSE(panel.overlaps({.min = second, .max = second + map.plateRoom.toldSize}));
  browser.choose(std::string{browser.selection().told()});
  CHECK_FALSE(valueOf<bool>(marks.settings(map.scene()), "world_map.plate"));
}

TEST_CASE("a filter marks what it finds and the player's plate shrinks after a while") {
  OpenMap map;
  map.tour.filter(0);
  WorldMapMarks marks;
  const auto settings = marks.settings(map.scene());
  REQUIRE(valueOf<double>(settings, "world_map.badges") == 1.0);
  CHECK(valueOf<std::string>(settings, "world_map.badge.0.service") == "shop");
  CHECK(valueOf<bool>(settings, "world_map.badge.0.found"));
  CHECK_FALSE(valueOf<bool>(settings, "world_map.me_full"));
  CHECK(valueOf<bool>(marks.settings(map.scene(1.0F)), "world_map.me_full"));
}
