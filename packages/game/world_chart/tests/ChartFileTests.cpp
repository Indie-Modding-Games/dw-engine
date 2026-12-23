#include <CoreYaml.hpp>
#include <FileSystem.hpp>
#include <JsonSchema.hpp>
#include <VirtualFileSystem.hpp>

#include <array>
#include <filesystem>
#include <format>
#include <fstream>
#include <iterator>

#include "ChartFixture.hpp"

using namespace dwe::game::world_chart;
using namespace dwe::game::world_chart::testing;

namespace {

std::string fileText(const std::filesystem::path& file) {
  std::ifstream stream{file};
  REQUIRE(stream.good());
  return {std::istreambuf_iterator<char>{stream}, {}};
}

void checkSchema(std::string_view yaml) {
  const auto source = fileText(std::filesystem::path{DWE_SCHEMA_DIR} / "world_chart.schema.json");
  const auto parsed = dwe::core::parseYaml(source);
  REQUIRE_MESSAGE(parsed.has_value(), errorOf(parsed));
  const auto schema = dwe::core::JsonSchema::compile(*parsed);
  REQUIRE_MESSAGE(schema.has_value(), errorOf(schema));
  const auto document = dwe::core::parseYaml(yaml);
  REQUIRE_MESSAGE(document.has_value(), errorOf(document));
  for (const auto& problem : schema->check(*document).problems) {
    FAIL_CHECK(std::format("{}: {}", problem.path, problem.message));
  }
}

void addPack(dwe::assets::MemoryFileSystem& files, std::string_view id, std::string_view layer,
             std::string_view chart) {
  files.addFile(std::format("packs/{}/pack.yaml", id),
                std::format("id: {}\nversion: 1.0.0\nlayer: {}\npriority: 1\n", id, layer));
  files.addFile(std::format("packs/{}/world_map/chart.yaml", id), chart);
}

} // namespace

TEST_CASE("the game's own chart follows its schema and names nothing that is not there") {
  const std::string yaml = fileText(std::filesystem::path{DWE_GAME_PACK} / "world_map/chart.yaml");
  checkSchema(yaml);
  const WorldChart chart = chartOf(yaml);
  const auto checked = checkWorldChart(chart);
  CHECK_MESSAGE(checked.has_value(), errorOf(checked));
  CHECK(chart.zones.size() == 28);
  CHECK(chart.maps.size() == 242);
  for (const Zone& zone : chart.zones) {
    CHECK_MESSAGE(zone.nameSlot.has_value(), zone.id);
    CHECK_MESSAGE(!zone.outlines.empty(), zone.id);
  }
}

TEST_CASE("the example charts follow the schema") {
  checkSchema(SmallChart);
  checkSchema(CaveLayer);
}

TEST_CASE("a chart reads names by slot or by key, services, roads and pictures") {
  const WorldChart chart = chartOf(SmallChart);
  CHECK(chart.zone("village")->nameSlot == 7);
  CHECK(chart.zone("wood")->nameKey == "t.wood");
  CHECK(chart.place("hollow")->anchor == "glade");
  CHECK(chart.place("hollow")->hanging == Hanging::Below);
  CHECK(chart.place("square")->services ==
        std::vector{Service::Shop, Service::Toilet, Service::Bird});
  CHECK(chart.placeOfMap("vill02")->id == "dock");
  CHECK(chart.placeOfMap("nowhere") == nullptr);
  CHECK(chart.pictures.front().columns == 4);
  CHECK(chart.zoneAt({40, 20})->id == "wood");
  CHECK(chart.zoneAt({28, 20}) == nullptr);
  CHECK(chart.roads.back().kind == RoadKind::Bird);
}

TEST_CASE("a wrong kind, a short path and an unknown key are errors") {
  CHECK_FALSE(
      parseWorldChart("roads: [{from: a, to: b, kind: train, path: [[0, 0], [1, 1]]}]", "x"));
  CHECK_FALSE(parseWorldChart("roads: [{from: a, to: b, kind: walk, path: [[0, 0]]}]", "x"));
  CHECK_FALSE(parseWorldChart("rivers: []", "x"));
  CHECK_FALSE(parseWorldChart("pictures: [{image: a, box: [0, 0, 0, 4]}]", "x"));
}

TEST_CASE("a layer adds to the chart and replaces what has the same id") {
  const WorldChart joined = withLayer(chartOf(SmallChart), chartOf(CaveLayer));
  REQUIRE(checkWorldChart(joined));
  CHECK(joined.places.size() == 6);
  CHECK(joined.place("hollow")->nameKey == "t.new_hollow");
  CHECK(joined.lands.size() == 2);
  CHECK(joined.bounds().min.y == doctest::Approx(-150));
  CHECK(joined.placeOfMap("cave01")->id == "grotto");
}

TEST_CASE("the sea a layer brings goes under the island") {
  const WorldChart joined = withLayer(chartOf(SmallChart), chartOf(CaveLayer));
  REQUIRE(joined.pictures.size() == 2);
  CHECK(joined.pictures.front().image == "map/north");
  CHECK(joined.pictures.back().image == "map/isle");
}

TEST_CASE("only the layers of the packs that play now are in the chart") {
  dwe::assets::MemoryFileSystem files;
  addPack(files, "game", "base", SmallChart);
  addPack(files, "caves", "mods", CaveLayer);
  addPack(files, "broken", "mods", "zones: 4");
  addPack(files, "lost", "mods", "places: [{id: attic, zone: nowhere, at: [1, 1], name: t.attic}]");
  const std::array<std::filesystem::path, 4> folders{"packs/game", "packs/caves", "packs/broken",
                                                     "packs/lost"};
  const auto mounted = dwe::assets::VirtualFileSystem::mount(files, folders);
  REQUIRE_MESSAGE(mounted.has_value(), errorOf(mounted));
  const auto layers = loadChartLayers(*mounted);
  REQUIRE_MESSAGE(layers.has_value(), errorOf(layers));
  CHECK(layers->size() == 3);
  CHECK(layers->front().pack == "game");
  const WorldChart alone = activeChart(*layers, [](std::string_view) { return false; });
  CHECK(alone.place("grotto") == nullptr);
  const WorldChart all = activeChart(*layers, [](std::string_view) { return true; });
  CHECK(all.place("grotto") != nullptr);
  CHECK(all.place("attic") == nullptr);
}
