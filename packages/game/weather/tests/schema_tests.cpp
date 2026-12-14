#include <WeatherClimate.hpp>

#include <doctest/doctest.h>

#include <filesystem>
#include <string>

#include "SchemaCheck.hpp"

namespace {

using weather_test::problemsOf;
using weather_test::readText;

dwe::core::JsonSchema weatherSchema() {
  return weather_test::schemaNamed("field_weather.schema.json");
}

} // namespace

TEST_CASE("the pack's field weather follows its schema and loads") {
  const std::string pack =
      readText(std::filesystem::path{DWE_GAME_PACK} / "field" / "weather.yaml");
  const dwe::core::JsonSchema schema = weatherSchema();
  CHECK(problemsOf(schema, pack).empty());
  CHECK(dwe::game::weather::parseClimateRules(pack).has_value());
  // The schema refuses what the loader refuses: a front without its delay, a neighbour that is
  // not an id.
  const std::string head = "period_hours: 3\nkeep_chance: 0.5\nfade_seconds: 8\n"
                           "areas:\n  - id: a\n    maps: [a*]\n    weights: { clear: 1 }\n";
  CHECK(problemsOf(schema, head).empty());
  CHECK_FALSE(problemsOf(schema, head + "fronts: { chance: 0.5, reach: 1 }\n").empty());
  CHECK_FALSE(problemsOf(schema, head + "    neighbours: [\"Not An Id\"]\n").empty());
}

TEST_CASE("an area can list a pack's maps by their pack-prefixed ids") {
  const dwe::core::JsonSchema schema = weatherSchema();
  const std::string yaml = "period_hours: 3\nkeep_chance: 0.5\nfade_seconds: 8\n"
                           "no_weather: [extra:cave*]\n"
                           "areas:\n  - id: a\n    maps: [a*, extra:shore01]\n"
                           "    weights: { clear: 1 }\n";
  CHECK(problemsOf(schema, yaml).empty());
  const auto rules = dwe::game::weather::parseClimateRules(yaml);
  REQUIRE(rules.has_value());
  REQUIRE(rules->areaOf("extra:shore01", false) != nullptr);
  CHECK(rules->areaOf("extra:shore01", false)->id == "a");
  CHECK(rules->areaOf("extra:cave02", false) == nullptr);
  CHECK(rules->areaOf("shore01", false) == nullptr);
}
