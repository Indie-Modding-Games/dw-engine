#include <CoreYaml.hpp>
#include <JsonSchema.hpp>
#include <Ruleset.hpp>
#include <Specialties.hpp>

#include <doctest/doctest.h>

#include <array>
#include <filesystem>
#include <format>
#include <fstream>
#include <iterator>
#include <string>
#include <string_view>
#include <vector>

#include "ruleset_fixture.hpp"

namespace dwe::ruleset {

namespace {

using testing::checkSchema;
using testing::errorOf;
using Chart = std::vector<std::vector<std::int32_t>>;

constexpr std::string_view TwoAdded = R"(added:
  - id: light
    name: test.specialty.light
    icon: /ui/test/light.png
    spark: 1
    techniques: [glow, test:flare]
    attack: [10, 10, 20, 10]
    defense: [10, 5]
  - id: shade
    name: test.specialty.shade
    techniques: [gloom]
    attack: [10, 10, 10, 30]
    defense: [10, 10]
)";

Section specialtySectionOf(std::string_view text) {
  auto node = core::parseYaml(text);
  REQUIRE_MESSAGE(node.has_value(), errorOf(node));
  return {.name = std::string{SpecialtiesSection},
          .owner = "test",
          .file = "rules/test/specialties.yaml",
          .node = std::move(*node)};
}

const Chart Base{{10, 20}, {5, 10}};

constexpr std::string_view Extras = R"(critical:
  chance_percent: 5
  damage_percent: 200
win_stat_gain:
  divisor: 500
stat_scaling:
  stat_cap: 4999
enemy_variety:
  weak_power_below: 40
)";

} // namespace

TEST_CASE("a specialties section lists the added specialties in order") {
  const auto rules = readSpecialtyRules(specialtySectionOf(TwoAdded), 2);
  REQUIRE_MESSAGE(rules.has_value(), errorOf(rules));
  REQUIRE(rules->added.size() == 2);
  CHECK(rules->added[0].id == "light");
  CHECK(rules->added[0].nameKey == "test.specialty.light");
  CHECK(rules->added[0].icon == "/ui/test/light.png");
  CHECK(rules->added[0].spark == 1);
  CHECK(rules->added[0].techniques == std::vector<std::string>{"glow", "test:flare"});
  CHECK(rules->added[1].icon.empty());
  CHECK_FALSE(rules->added[1].spark.has_value());
}

TEST_CASE("the added specialties grow the base chart by their rows and columns") {
  const auto rules = readSpecialtyRules(specialtySectionOf(TwoAdded), 2);
  REQUIRE_MESSAGE(rules.has_value(), errorOf(rules));
  const auto chart = specialtyChart(Base, *rules);
  REQUIRE_MESSAGE(chart.has_value(), errorOf(chart));
  CHECK(*chart == Chart{{10, 20, 10, 10}, {5, 10, 5, 10}, {10, 10, 20, 10}, {10, 10, 10, 30}});
}

TEST_CASE("a whole chart replaces the rows the entries give") {
  std::string text{TwoAdded};
  text += "chart: [[1, 2, 3, 4], [5, 6, 7, 8], [9, 10, 11, 12], [13, 14, 15, 16]]\n";
  const auto rules = readSpecialtyRules(specialtySectionOf(text), 2);
  REQUIRE_MESSAGE(rules.has_value(), errorOf(rules));
  const auto chart = specialtyChart(Base, *rules);
  REQUIRE_MESSAGE(chart.has_value(), errorOf(chart));
  CHECK(chart->at(3).at(0) == 13);
}

TEST_CASE("no added specialty leaves the base chart as it is") {
  const auto chart = specialtyChart(Base, SpecialtyRules{});
  REQUIRE_MESSAGE(chart.has_value(), errorOf(chart));
  CHECK(*chart == Base);
}

TEST_CASE("a specialties section refuses lists that do not fit the chart") {
  CHECK_FALSE(readSpecialtyRules(specialtySectionOf(R"(added:
  - { id: light, name: n, techniques: [], attack: [10, 10], defense: [10, 10] }
)"),
                                 2)
                  .has_value());
  CHECK_FALSE(readSpecialtyRules(specialtySectionOf(R"(added:
  - { id: light, name: n, techniques: [], attack: [10, 10, 10], defense: [10, 10] }
  - { id: light, name: n, techniques: [], attack: [10, 10, 10], defense: [10, 10] }
)"),
                                 2)
                  .has_value());
  CHECK_FALSE(readSpecialtyRules(specialtySectionOf(R"(added:
  - { id: light, name: n, spark: 9, techniques: [], attack: [10, 10, 10], defense: [10, 10] }
)"),
                                 2)
                  .has_value());
}

TEST_CASE("the specialties and battle extras sections follow their schemas") {
  checkSchema(SpecialtiesSection, R"(added:
  - id: light
    name: test.specialty.light
    icon: /ui/test/light.png
    spark: 4
    techniques: [glow, test:flare]
    attack: [10, 10, 10, 10, 10, 10, 10, 20]
    defense: [10, 10, 10, 10, 10, 10, 5]
)");
  checkSchema("battle_extras", Extras);
}

TEST_CASE("a pack's ruleset lists its specialties beside the base game's sections") {
  testing::FixturePacks packs;
  packs.files.addFile("rules/rules/small/ruleset.yaml", R"(id: small
name: Small
version: 1.0.0
description: A ruleset for the tests.
tables:
  digimon: data/digimon
  raise: data/raise
sections: [clock, care, specialties]
)");
  packs.files.addFile("rules/rules/small/specialties.yaml", std::string{TwoAdded});
  const auto ruleset = loadRuleset(packs.mount(), "small");
  REQUIRE_MESSAGE(ruleset.has_value(), errorOf(ruleset));
  const auto rules = readSpecialtyRules(*ruleset, 2);
  REQUIRE_MESSAGE(rules.has_value(), errorOf(rules));
  CHECK(rules->added.size() == 2);
  testing::FixturePacks plain;
  const auto without = loadRuleset(plain.mount(), "small");
  REQUIRE_MESSAGE(without.has_value(), errorOf(without));
  const auto none = readSpecialtyRules(*without, 2);
  REQUIRE_MESSAGE(none.has_value(), errorOf(none));
  CHECK(none->empty());
}

} // namespace dwe::ruleset
