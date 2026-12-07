#include <ChartLayout.hpp>
#include <SpeciesCatalog.hpp>

#include <doctest/doctest.h>

#include <algorithm>
#include <format>
#include <ranges>
#include <string>
#include <string_view>

#include "SpeciesMount.hpp"

namespace dwe::species {

namespace {

using test_support::TempFolder;

// Every Champion place but the last row's two right ones taken, and the rookie a row above.
assets::EvolutionChart fullChampionBox() {
  assets::EvolutionChart chart{.image = "texture/chart", .entries = {}};
  chart.entries.push_back({.digimon = "species_a", .index = 0, .x = 104, .y = 43});
  const ChartBox& champions = originalChartGrid().at(3);
  for (const std::int32_t x : champions.columns) {
    for (const std::int32_t y : champions.rows) {
      if (y != champions.rows.back() || x < champions.columns.at(2)) {
        chart.entries.push_back(
            {.digimon = std::format("c{}_{}", x, y), .index = 1, .x = x, .y = y});
      }
    }
  }
  return chart;
}

const assets::ChartCell& cellOf(const assets::EvolutionChart& chart, std::string_view id) {
  return *std::ranges::find(chart.entries, id, &assets::ChartCell::digimon);
}

// The chart laid out with the species installed in `folder`.
assets::EvolutionChart layoutWith(const TempFolder& folder, const assets::EvolutionChart& base,
                                  ChartLayoutInput input) {
  const test::SpeciesMount mount{folder};
  REQUIRE_MESSAGE(mount.files, mount.error);
  const auto catalog = SpeciesCatalog::read(*mount.files);
  REQUIRE_MESSAGE(catalog, catalog.error().message);
  input.catalog = &*catalog;
  return layoutChart(base, input);
}

} // namespace

TEST_CASE("an installed species takes the free place of its level's box nearest to its hint, "
          "with its own icon") {
  const TempFolder folder;
  test::writeSpecies(folder, "sample.pebble");
  folder.write("sample.pebble/chart.yaml", "near: species_a\n");
  folder.write("sample.pebble/icon.png", "png");
  test::writeSpecies(folder, "sample.unreached");

  const assets::EvolutionChart base = fullChampionBox();
  const assets::EvolutionChart chart =
      layoutWith(folder, base,
                 {.catalog = nullptr,
                  .species = nullptr,
                  .reached = [](std::string_view id) { return id == "sample:pebble"; },
                  .hasAsset = [](std::string_view) { return true; }});
  REQUIRE(chart.entries.size() == base.entries.size() + 1);
  CHECK(std::ranges::equal(base.entries | std::views::transform(&assets::ChartCell::digimon),
                           chart.entries | std::views::take(base.entries.size()) |
                               std::views::transform(&assets::ChartCell::digimon)));
  const assets::ChartCell& pebble = cellOf(chart, "sample:pebble");
  CHECK(pebble.x == 189);
  CHECK(pebble.y == originalChartGrid().at(3).rows.back());
  CHECK(pebble.image == "digimon/sample/pebble/icon");
}

TEST_CASE("an installed species with no icon borrows the one of the cell it is near") {
  const TempFolder folder;
  test::writeSpecies(folder, "sample.pebble");
  folder.write("sample.pebble/chart.yaml", "near: species_a\n");

  assets::EvolutionChart base = fullChampionBox();
  base.entries.front().u = 64;
  base.entries.front().v = 128;
  const assets::EvolutionChart chart = layoutWith(
      folder, base,
      {.catalog = nullptr, .species = nullptr, .reached = {}, .hasAsset = [](std::string_view) {
         return false;
       }});
  const assets::ChartCell& pebble = cellOf(chart, "sample:pebble");
  CHECK(pebble.image.empty());
  CHECK(pebble.u == 64);
  CHECK(pebble.v == 128);
}

TEST_CASE("an installed Mega (level 6) takes a place of the Mega box, right of the Ultimate one") {
  const TempFolder folder;
  test::writeSpecies(folder, "sample.summit");
  folder.write("sample.summit/species.yaml", "format: 1\nid: sample.summit\nlevel: 6\n");
  folder.write("sample.summit/chart.yaml", "near: species_a\n");

  const assets::EvolutionChart chart =
      layoutWith(folder, fullChampionBox(),
                 {.catalog = nullptr, .species = nullptr, .reached = {}, .hasAsset = {}});
  const assets::ChartCell& summit = cellOf(chart, "sample:summit");
  const ChartBox& megas = originalChartGrid().at(5);
  CHECK(summit.x == megas.columns.front());
  CHECK(summit.x > originalChartGrid().at(4).columns.back());
  CHECK(summit.y == megas.rows.front());
}

} // namespace dwe::species
