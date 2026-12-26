#include <CarerBins.hpp>
#include <CoreYaml.hpp>
#include <JsonSchema.hpp>

#include <doctest/doctest.h>

#include <algorithm>
#include <filesystem>
#include <format>
#include <fstream>
#include <set>
#include <sstream>
#include <string>

namespace {

using dwe::game::carer::parseTrashBins;

std::string readText(const std::filesystem::path& path) {
  std::ifstream file{path};
  std::stringstream text;
  text << file.rdbuf();
  return text.str();
}

std::string problemsOf(std::string_view schemaName, const std::string& yaml) {
  auto tree = dwe::core::parseYaml(readText(std::filesystem::path{DWE_SCHEMA_DIR} / schemaName));
  REQUIRE(tree.has_value());
  auto schema = dwe::core::JsonSchema::compile(*tree);
  REQUIRE(schema.has_value());
  auto document = dwe::core::parseYaml(yaml);
  REQUIRE(document.has_value());
  std::string problems;
  for (const dwe::core::SchemaProblem& problem : schema->check(*document).problems) {
    problems +=
        std::format("{}:{}: {}: {}\n", problem.line, problem.column, problem.path, problem.message);
  }
  return problems;
}

} // namespace

TEST_CASE("the pack's trash bins follow their schema and load") {
  const std::string pack =
      readText(std::filesystem::path{DWE_GAME_PACK} / "field" / "trash_bins.yaml");
  CHECK(problemsOf("field_trash_bins.schema.json", pack).empty());
  auto bins = parseTrashBins(pack);
  REQUIRE_MESSAGE(bins, (bins ? std::string{} : bins.error().message));
  const auto city = dwe::game::carer::cityBins(*bins);
  CHECK(city == std::vector<std::string>{"city_toilet"});
  CHECK(std::ranges::all_of(*bins, [](const auto& bin) {
    return bin.model == std::format("props/trash_bin_{}", bin.id);
  }));
  const auto town = std::ranges::find(*bins, "city_toilet", &dwe::game::carer::TrashBin::id);
  REQUIRE(town != bins->end());
  CHECK(town->on("twna01"));
  CHECK(town->on("twna13"));
  CHECK_FALSE(town->on("twnb01"));
  CHECK_FALSE(std::ranges::any_of(*bins, [](const auto& bin) { return bin.on("trai00"); }));
}

TEST_CASE("the pack's bins stand one to a map") {
  auto bins =
      parseTrashBins(readText(std::filesystem::path{DWE_GAME_PACK} / "field" / "trash_bins.yaml"));
  REQUIRE(bins);
  std::set<std::string, std::less<>> maps;
  for (const auto& bin : *bins) {
    for (const std::string& map : bin.maps) {
      CHECK_MESSAGE(maps.insert(map).second, map);
    }
  }
  CHECK(bins->size() == 10);
}

TEST_CASE("a bin without a model of its own gets the document's") {
  auto bins = parseTrashBins("model: m\nbins:\n"
                             "  - {id: a, maps: [x], position: [50, 50]}\n"
                             "  - {id: b, maps: [y], position: [50, 50], model: own}\n");
  REQUIRE(bins);
  CHECK(bins->at(0).model == "m");
  CHECK(bins->at(1).model == "own");
}

TEST_CASE("a trash bin needs a map, a unique id and an original rotation") {
  const std::string head = "model: m\nbins:\n";
  CHECK(parseTrashBins(head + "  - {id: a, maps: [x], position: [50, 50]}\n"));
  CHECK_FALSE(parseTrashBins(head + "  - {id: a, maps: [], position: [50, 50]}\n"));
  CHECK_FALSE(parseTrashBins(head + "  - {id: a, maps: [x], position: [50, 50]}\n"
                                    "  - {id: a, maps: [y], position: [50, 50]}\n"));
  CHECK_FALSE(parseTrashBins(head + "  - {id: a, maps: [x], position: [50, 50], facing: 4096}\n"));
  CHECK_FALSE(parseTrashBins(head + "  - {id: a, maps: [x], position: [50, 50], colour: red}\n"));
}

TEST_CASE("the pack's poop care rules follow their schema") {
  const std::string pack =
      readText(std::filesystem::path{DWE_GAME_PACK} / "rules" / "original" / "poop_care.yaml");
  CHECK(problemsOf("ruleset_poop_care.schema.json", pack).empty());
}
