#include <WorldChartPoints.hpp>
#include <WorldChartRoads.hpp>

#include "ChartFixture.hpp"

using namespace dwe::game::world_chart;
using namespace dwe::game::world_chart::testing;

TEST_CASE("the player knows the places of his visited maps and what is one road away") {
  const WorldChart chart = chartOf(SmallChart);
  const RoadNetwork roads{chart};
  const Known known = roads.known({"vill02", "unmapped"}, "vill01");
  CHECK(known.here == "square");
  CHECK(known.places == Names{"dock", "square"});
  CHECK(known.zones == Names{"village"});
  CHECK(known.nextPlaces == Names{"dock", "glade"});
  CHECK(known.nextZones == Names{"wood"});
  CHECK(roads.known({}, "nowhere").here.empty());
}

TEST_CASE("a route goes over known places, takes the bird from its stop and skips the maze") {
  const WorldChart chart = chartOf(SmallChart);
  const RoadNetwork roads{chart};
  const Known known = roads.known({"vill01", "wood01", "wood02"}, "vill02");
  const auto way = roads.route(known, "hollow", "square");
  REQUIRE(way);
  CHECK(way->steps.size() == 3);
  CHECK(way->steps.front().back);
  CHECK(way->path.front() == glm::vec2{20, 35});
  CHECK(way->path.back() == glm::vec2{60, 35});
  CHECK(way->transports(chart) == std::vector{RoadKind::Lift});
  CHECK_FALSE(roads.route(known, "top", "square"));
  const Known seen = roads.known({"vill01", "peak01"}, "vill01");
  CHECK(roads.route(seen, "top", "square")->transports(chart) == std::vector{RoadKind::Bird});
  CHECK_FALSE(roads.route(seen, "top", ""));
}

TEST_CASE("a fall is taken one way, and the way to the place itself has no steps") {
  const WorldChart chart = chartOf(SmallChart);
  const RoadNetwork roads{chart};
  const Known top = roads.known({"wood01", "peak01"}, "peak01");
  CHECK(roads.route(top, "glade", "")->steps.size() == 1);
  CHECK(roads.route(top, "top", "")->steps.empty());
  const Known glade = roads.known({"wood01", "peak01"}, "wood01");
  CHECK_FALSE(roads.route(glade, "top", ""));
}

TEST_CASE("a zone's goal is its place with the shortest way") {
  const WorldChart chart = chartOf(SmallChart);
  const RoadNetwork roads{chart};
  const Known known = roads.known({"wood01", "wood02"}, "vill01");
  CHECK(roads.nearestIn(known, "wood", "") == "glade");
  CHECK_FALSE(roads.nearestIn(known, "peak", ""));
}

TEST_CASE("pushing the stick chooses the nearest point that way") {
  const std::vector<Point> points{{"a", {0, 0}}, {"b", {10, 1}}, {"c", {6, 9}}, {"d", {-5, 0}}};
  CHECK(pointTowards(points, "a", {1, 0})->id == "b");
  CHECK(pointTowards(points, "a", {0, 1})->id == "c");
  CHECK(pointTowards(points, "a", {-1, 0})->id == "d");
  CHECK(pointTowards(points, "a", {0, -1}) == nullptr);
  CHECK(pointTowards(points, "z", {1, 0}) == nullptr);
}

TEST_CASE("the pointer picks a zone from afar and its places up close, only shown ones") {
  const WorldChart chart = chartOf(SmallChart);
  const Known known = RoadNetwork{chart}.known({}, "vill01");
  const Frame frame{chart.bounds(), chart.lands.front().box, {}};
  View view{.frame = frame, .centre = {50, 25}, .scale = frame.homeScale()};
  CHECK(pointUnder(chart, known, view, view.toScreen({50, 25}), 34) == "wood");
  CHECK(pointUnder(chart, known, view, view.toScreen({20, 35}), 34) == "dock");
  CHECK_FALSE(pointUnder(chart, known, view, view.toScreen({60, 35}), 34));
  view.scale *= 3.0F;
  CHECK(pointUnder(chart, known, view, view.toScreen({50, 25}), 34) == "glade");
  CHECK(pointsAt(chart, known, Level::Zone).size() == 3);
}

TEST_CASE("a road leaves by one of the eight sides") {
  const std::vector<glm::vec2> east{{0, 0}, {4, 0}};
  const std::vector<glm::vec2> north{{0, 0}, {0, -4}};
  const std::vector<glm::vec2> southWest{{0, 0}, {-3, 3}};
  CHECK(compassOf(east) == Compass::East);
  CHECK(compassOf(north) == Compass::North);
  CHECK(compassOf(southWest) == Compass::SouthWest);
}

TEST_CASE("a zone has the services of the places the player has been to, each once") {
  const WorldChart chart = chartOf(SmallChart);
  const Known known = RoadNetwork{chart}.known({}, "vill01");
  CHECK(servicesIn(chart, known, "village") ==
        std::vector{Service::Toilet, Service::Shop, Service::Bird});
}
