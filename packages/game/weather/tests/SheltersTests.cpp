// field/weather_shelters.yaml (apps/docs/modules/game/weather.md, «Presentation»).

#include <CoreYaml.hpp>
#include <JsonSchema.hpp>
#include <WeatherShelters.hpp>

#include <doctest/doctest.h>

#include <filesystem>
#include <fstream>
#include <sstream>
#include <string>

using dwe::game::weather::parseWeatherShelters;
using dwe::game::weather::ShelterRect;

namespace {

std::string readText(const std::filesystem::path& path) {
  std::ifstream file{path};
  std::stringstream text;
  text << file.rdbuf();
  return text.str();
}

} // namespace

TEST_CASE("the pack's weather shelters follow their schema and load") {
  const std::string pack =
      readText(std::filesystem::path{DWE_GAME_PACK} / "field" / "weather_shelters.yaml");
  auto schemaTree = dwe::core::parseYaml(
      readText(std::filesystem::path{DWE_SCHEMA_DIR} / "field_weather_shelters.schema.json"));
  REQUIRE(schemaTree.has_value());
  auto schema = dwe::core::JsonSchema::compile(*schemaTree);
  REQUIRE(schema.has_value());
  auto document = dwe::core::parseYaml(pack);
  REQUIRE(document.has_value());
  CHECK(schema->check(*document).problems.empty());
  const auto shelters = parseWeatherShelters(pack);
  REQUIRE(shelters.has_value());
  CHECK_FALSE(shelters->of("twna01").empty());
  CHECK(shelters->of("twna12").size() > shelters->of("twna01").size());
  CHECK(shelters->of("mayo01").empty());
}

TEST_CASE("a map gets the rectangles of every shelter that matches it") {
  const auto shelters = parseWeatherShelters(R"(
shelters:
  - maps: [town*]
    rects: [{ x: 0, y: 0, width: 10, height: 10 }]
  - maps: [town02]
    rects: [{ x: 20, y: 30, width: 4, height: 5 }]
)");
  REQUIRE(shelters.has_value());
  CHECK(shelters->of("town01").size() == 1);
  REQUIRE(shelters->of("town02").size() == 2);
  CHECK(shelters->of("town02")[1] == ShelterRect{.x = 20, .y = 30, .width = 4, .height = 5});
  CHECK(shelters->of("forest").empty());
  const ShelterRect rect{.x = 20, .y = 30, .width = 4, .height = 5};
  CHECK(rect.contains(20.0F, 30.0F));
  CHECK(rect.contains(23.9F, 34.9F));
  CHECK_FALSE(rect.contains(24.0F, 30.0F));
}

TEST_CASE("bad weather shelters are errors") {
  CHECK_FALSE(parseWeatherShelters(
                  "shelters: [{ maps: [a], rects: [{ x: 0, y: 0, width: 0, height: 4 }] }]")
                  .has_value());
  CHECK_FALSE(parseWeatherShelters(
                  "shelters: [{ maps: ['*'], rects: [{ x: 0, y: 0, width: 2, height: 4 }] }]")
                  .has_value());
  CHECK_FALSE(parseWeatherShelters("shelters: [{ maps: [a] }]").has_value());
  CHECK_FALSE(parseWeatherShelters("shelter: []").has_value());
}
