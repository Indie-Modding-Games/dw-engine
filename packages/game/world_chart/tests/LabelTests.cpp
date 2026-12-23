#include <WorldChartFog.hpp>
#include <WorldChartLabels.hpp>
#include <WorldChartPoints.hpp>
#include <WorldChartSearch.hpp>

#include <algorithm>
#include <array>
#include <filesystem>
#include <fstream>
#include <iterator>

#include "ChartFixture.hpp"

using namespace dwe::game::world_chart;
using namespace dwe::game::world_chart::testing;

namespace {

WorldChart gameChart() {
  std::ifstream file{std::filesystem::path{DWE_GAME_PACK} / "world_map/chart.yaml"};
  return chartOf(std::string{std::istreambuf_iterator<char>{file}, {}});
}

Known everything(const WorldChart& chart, std::string_view here) {
  std::set<std::string, std::less<>> maps;
  for (const auto& [map, spot] : chart.maps) {
    maps.insert(map);
  }
  return RoadNetwork{chart}.known(maps, here);
}

// The game's own chart, with every map visited and names of a likely width.
struct RealMap {
  WorldChart chart = gameChart();
  Known known = everything(chart, "mayo01");
  Frame frame{chart.bounds(), chart.lands.front().box, {}};
  LabelScene scene{.chart = chart, .known = known, .view = {.frame = frame, .centre = {80, 50}}};

  RealMap() {
    for (const Zone& zone : chart.zones) {
      scene.texts[zone.id] = {.text = zone.id, .width = static_cast<float>(zone.id.size()) * 0.55F};
    }
    for (const Place& place : chart.places) {
      scene.texts[place.id] = {.text = place.nameKey, .width = 7.5F};
    }
  }

  std::vector<Label> labelsAt(float zoom) {
    scene.view.scale = frame.homeScale() * zoom;
    return placeLabels(scene);
  }

  Box boxOf(const Label& label) const {
    const glm::vec2 middle = (label.at * scene.view.scale) + label.offset;
    const glm::vec2 half{scene.texts.at(label.id).width * label.size * 0.5F, label.size * 0.5F};
    return {.min = middle - half, .max = middle + half};
  }
};

} // namespace

TEST_CASE("no name of the real map lies over another or over a big point, at any zoom") {
  RealMap map;
  for (const float zoom : {1.0F, 1.5F, 2.2F, 3.5F}) {
    const auto labels = map.labelsAt(zoom);
    CAPTURE(zoom);
    CHECK(labels.size() >= 15);
    for (const Label& label : labels) {
      const Box box = map.boxOf(label);
      for (const Label& other : labels) {
        CHECK_MESSAGE((&label == &other || !box.overlaps(map.boxOf(other))), label.id, " over ",
                      other.id);
      }
      for (const Point& point : pointsAt(map.chart, map.known, map.scene.view.level())) {
        CHECK_MESSAGE(!box.contains(point.at * map.scene.view.scale), label.id, " over ", point.id);
      }
    }
  }
}

TEST_CASE("the zones' names leave the stops of the roads in sight") {
  RealMap map;
  for (const Label& label : map.labelsAt(1.0F)) {
    const Box box = map.boxOf(label);
    for (const Place& place : map.chart.places) {
      CHECK_MESSAGE(!box.contains(place.at * map.scene.view.scale), label.id, " over ", place.id);
    }
  }
}

TEST_CASE("names stay off kept boxes, unknown zones and the player's own zone") {
  const WorldChart chart = chartOf(SmallChart);
  const Known known = RoadNetwork{chart}.known({"wood01"}, "vill01");
  const Frame frame{chart.bounds(), chart.lands.front().box, {}};
  LabelScene scene{.chart = chart,
                   .known = known,
                   .view = {.frame = frame, .centre = {50, 25}, .scale = frame.homeScale()}};
  for (const std::string_view zone : {"village", "wood", "peak"}) {
    scene.texts[std::string{zone}] = {.text = std::string{zone}, .width = 3.0F};
  }
  const auto labels = placeLabels(scene);
  REQUIRE(labels.size() == 1);
  CHECK(labels.front().id == "wood");
  // The road down to the hollow leaves the wood from below.
  CHECK(labels.front().offset.y < 0.0F);
  const glm::vec2 at = labels.front().at * scene.view.scale;
  scene.kept.push_back({.min = at + glm::vec2{-200, -60}, .max = at + glm::vec2{200, -5}});
  CHECK(placeLabels(scene).front().offset.y > 0.0F);
}

TEST_CASE("a name goes where it shows whole, off the screen's edge and the panels") {
  RealMap map;
  const std::vector<Label> free = map.labelsAt(1.0F);
  const Label& first = free.front();
  const Box box = map.boxOf(first);
  const float edge = box.centre().x;
  map.scene.sight = first.offset.x > 0.0F ? Box{.min = {-9999.0F, -9999.0F}, .max = {edge, 9999.0F}}
                                          : Box{.min = {edge, -9999.0F}, .max = {9999.0F, 9999.0F}};
  const auto moved = map.labelsAt(1.0F);
  const auto again = std::ranges::find(moved, first.id, &Label::id);
  REQUIRE(again != moved.end());
  CHECK(map.scene.sight->contains(map.boxOf(*again).min));
  CHECK(map.scene.sight->contains(map.boxOf(*again).max));
  map.scene.sight.reset();
  map.scene.panels = {box};
  const auto clear = map.labelsAt(1.0F);
  CHECK_FALSE(map.boxOf(*std::ranges::find(clear, first.id, &Label::id)).overlaps(box));
}

TEST_CASE("the mist covers what nobody has seen and leaves the visited clear") {
  const WorldChart chart = chartOf(SmallChart);
  const Known known = RoadNetwork{chart}.known({}, "vill01");
  const FogMask fog = fogOver(chart, known);
  CHECK(fog.at({10, 25}) < 8);
  CHECK(fog.at({90, 25}) > 245);
  CHECK(fog.at({50, 25}) > 200);
  CHECK(fog.at({50, 25}) < fog.at({90, 25}));
  CHECK(fog.at({-60, 25}) == 0);
  CHECK(fog.cover.size() == std::size_t{fog.width} * fog.height);
}

TEST_CASE("the search minds neither capitals nor accents, and shows first what starts with it") {
  const std::vector<SearchEntry> entries{{"lake", {"Lago del Dragón"}},
                                         {"den", {"Cueva honda", "Dragones"}},
                                         {"ice", {"ЛЕДНИК", "Žaluzie"}},
                                         {"empty", {}}};
  CHECK(searchChart(entries, "DRAGO", 7) == std::vector<std::string>{"den", "lake"});
  CHECK(searchChart(entries, "dragon", 1).size() == 1);
  CHECK(searchChart(entries, "ледник", 7) == std::vector<std::string>{"ice"});
  CHECK(searchChart(entries, "zalu", 7) == std::vector<std::string>{"ice"});
  CHECK(searchChart(entries, "", 7).empty());
  CHECK(foldedText("Ñandú Œuvre") == "nandu ouvre");
}
