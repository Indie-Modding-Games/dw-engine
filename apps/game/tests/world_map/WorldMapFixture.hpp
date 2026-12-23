#pragma once

#include <TestSupportUiPacks.hpp>
#include <WorldChartFile.hpp>

#include <doctest/doctest.h>

#include <fstream>
#include <iterator>
#include <set>
#include <string>
#include <string_view>

#include "world_map/WorldMapScene.hpp"

namespace dwe::app::test {

inline game::world_chart::WorldChart gameChart() {
  std::ifstream stream{test_support::gamePack() / "world_map/chart.yaml"};
  REQUIRE(stream.good());
  const std::string text{std::istreambuf_iterator<char>{stream}, std::istreambuf_iterator<char>{}};
  auto chart = game::world_chart::parseWorldChart(text, "chart");
  REQUIRE(chart.has_value());
  return std::move(*chart);
}

inline const ui::UiValue* valueOf(const screens::ScreenSettings& settings, std::string_view name) {
  const auto found = std::ranges::find(settings, name, &screens::ScreenSetting::name);
  return found != settings.end() ? &found->value : nullptr;
}

template <typename Value>
Value valueOf(const screens::ScreenSettings& settings, std::string_view name) {
  const ui::UiValue* value = valueOf(settings, name);
  REQUIRE_MESSAGE(value != nullptr, name);
  REQUIRE_MESSAGE(std::holds_alternative<Value>(*value), name);
  return std::get<Value>(*value);
}

// The game's own map open in the forest, whose player has been to the city by two of its glades.
struct OpenMap {
  game::world_chart::WorldChart chart = gameChart();
  game::world_chart::RoadNetwork roads{chart};
  game::world_chart::Visit visit{
      .chart = &chart,
      .roads = &roads,
      .known = roads.known({"twna01", "trai00", "mayo00", "mayo01_2"}, "mayo01"),
      .here = chart.spotOf("mayo01")->at,
      .birdFrom = {}};
  WorldMapNotes notes;
  WorldMapTour tour{visit, {}, notes};
  WorldMapFriends friends;
  WorldMapWriting writing;
  std::string partner = "agumon";
  WorldMapPlateRoom plateRoom{.size = {200.0F, 60.0F}, .toldSize = {180.0F, 50.0F}, .panels = {}};

  [[nodiscard]] WorldMapScene scene(float seconds = 10.0F) const {
    return {.tour = tour,
            .friends = friends,
            .writing = writing,
            .textSize = 1.0F,
            .partner = partner,
            .seconds = seconds,
            .plateRoom = plateRoom};
  }
  void settle() {
    for (int frame = 0; frame < 200; ++frame) {
      tour.browser().camera().update(0.016F);
    }
  }
};

} // namespace dwe::app::test
