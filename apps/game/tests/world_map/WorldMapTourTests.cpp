#include "WorldMapFixture.hpp"
#include "world_map/WorldMapPanels.hpp"
#include "world_map/WorldMapTour.hpp"

using namespace dwe::app;
using namespace dwe::app::test;
using dwe::game::world_chart::Level;
using dwe::game::world_chart::Service;

TEST_CASE("G sets the goal, takes it off and says why it cannot") {
  OpenMap map;
  map.tour.use(WorldMapTool::Goal);
  CHECK(map.tour.panels().notice == "world_map.choose_first");
  map.tour.browser().choose("twna");
  map.tour.use(WorldMapTool::Goal);
  CHECK(map.tour.notes().plan.goal() == "twna");
  CHECK(map.tour.notes().plan.route().has_value());
  map.tour.use(WorldMapTool::Goal);
  CHECK(map.tour.notes().plan.goal().empty());
  map.tour.browser().choose("mayo01");
  map.tour.use(WorldMapTool::Goal);
  CHECK(map.tour.panels().notice == "world_map.already_here");
  CHECK(map.tour.panels().notices == 2);
}

TEST_CASE("cancel closes what is open before it leaves the map") {
  OpenMap map;
  map.tour.browser().choose("mayo01");
  map.tour.use(WorldMapTool::Filters);
  map.tour.use(WorldMapTool::Search);
  CHECK(map.tour.press("cancel"));
  CHECK_FALSE(map.tour.panels().search.isOpen());
  CHECK(map.tour.press("cancel"));
  CHECK_FALSE(map.tour.panels().filters);
  CHECK(map.tour.press("cancel"));
  CHECK(map.tour.browser().selection().chosen.empty());
  map.settle();
  while (map.tour.browser().view().level() == Level::Zone) {
    CHECK(map.tour.press("cancel"));
    map.settle();
  }
  CHECK_FALSE(map.tour.press("cancel"));
}

TEST_CASE("the keys go over the filters in two columns and confirm switches one") {
  OpenMap map;
  map.tour.use(WorldMapTool::Filters);
  map.tour.press("down");
  map.tour.press("right");
  map.tour.press("confirm");
  CHECK(map.notes.filters.services == std::set{WorldMapFilterRows.at(3)});
  map.tour.press("confirm");
  CHECK_FALSE(map.notes.filters.any());
  map.tour.filter(WorldMapVisitedRow);
  CHECK(map.notes.filters.visited);
}

TEST_CASE("with a pad the search is written from the letters that may come next") {
  OpenMap map;
  map.tour.search().setNames(
      {{.id = "twna", .texts = {"Plaza"}}, {.id = "mayo01", .texts = {"Pino"}}});
  map.tour.use(WorldMapTool::Search);
  const WorldMapSearch& search = map.tour.panels().search;
  CHECK(search.letters().all() == std::vector<std::string>{"p"});
  map.tour.press("confirm");
  CHECK(search.letters().all() == std::vector<std::string>{"i", "l"});
  map.tour.press("right");
  map.tour.press("confirm");
  CHECK(search.text() == "pl");
  map.tour.press("cancel");
  CHECK(search.text() == "p");
  map.tour.press("down");
  map.tour.press("up");
  CHECK(search.letters().held());
  map.tour.press("down");
  map.tour.press("down");
  map.tour.press("confirm");
  CHECK(map.tour.browser().selection().chosen == "mayo01");
}

TEST_CASE("the search finds a place by its name, its zone's or what it has") {
  OpenMap map;
  const WorldMapWriting writing =
      worldMapWritingOf("native_forest\t6.5\tBosque Nativo\ntwna\t5\tPlaza\nmayo01\t4\tClaro\n"
                        "toilet\t3\tAseo\nbroken line",
                        map.tour.visit());
  CHECK(writing.texts.at("native_forest").width == 6.5F);
  CHECK(writing.texts.size() == 4);
  map.tour.search().setNames(writing.entries);
  map.tour.use(WorldMapTool::Search);
  map.tour.search().write("bosque");
  REQUIRE_FALSE(map.tour.panels().search.results().empty());
  CHECK(map.tour.panels().search.results().front() == "native_forest");
  while (!map.tour.panels().search.text().empty()) {
    map.tour.search().erase();
  }
  map.tour.search().write("aseo");
  CHECK(map.tour.panels().search.results() == std::vector<std::string>{"twna", "mayo01"});
  map.tour.press("down");
  map.tour.press("confirm");
  CHECK_FALSE(map.tour.panels().search.isOpen());
  CHECK(map.tour.browser().selection().chosen == "mayo01");
}

TEST_CASE("on a phone the card, the filters and the legend take turns") {
  OpenMap map;
  map.tour.browser().camera().resize({.size = {540.0F, 1170.0F}, .unit = 1.0F, .compact = true});
  const auto shows = [&](std::string_view panel) {
    return valueOf<bool>(worldMapPanels(map.scene()), panel);
  };
  map.tour.use(WorldMapTool::Filters);
  CHECK(shows("world_map.filters_open"));
  map.tour.browser().choose("mayo01");
  CHECK_FALSE(shows("world_map.filters_open"));
  map.tour.use(WorldMapTool::Filters);
  CHECK(shows("world_map.filters_open"));
  CHECK(map.tour.browser().selection().chosen.empty());
  map.tour.use(WorldMapTool::Legend);
  CHECK(shows("world_map.legend_open"));
  CHECK_FALSE(shows("world_map.filters_open"));
}
