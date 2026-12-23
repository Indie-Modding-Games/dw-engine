#pragma once

#include <WorldChart.hpp>
#include <WorldChartLabels.hpp>
#include <WorldChartPlan.hpp>
#include <WorldChartSearch.hpp>

#include <map>
#include <string>
#include <string_view>
#include <vector>

namespace dwe::app {

// The key of the name of a land, a zone or a place of the chart; empty when it has none.
[[nodiscard]] std::string worldMapNameKey(const game::world_chart::WorldChart& chart,
                                          std::string_view id);
[[nodiscard]] std::string worldMapServiceKey(game::world_chart::Service service);

// A name the document has to measure and read out (world_map.names).
struct WorldMapName {
  std::string id;
  std::string key;
};

// The zones and the places the player knows, and the services.
[[nodiscard]] std::vector<WorldMapName> worldMapNames(const game::world_chart::Visit& visit);

// What the document told of those names, in the player's language: the texts to find room for on
// the map and the ones the search looks in.
struct WorldMapWriting {
  std::map<std::string, game::world_chart::LabelText, std::less<>> texts;
  std::vector<game::world_chart::SearchEntry> entries;
};

[[nodiscard]] WorldMapWriting worldMapWritingOf(std::string_view report,
                                                const game::world_chart::Visit& visit);

} // namespace dwe::app
