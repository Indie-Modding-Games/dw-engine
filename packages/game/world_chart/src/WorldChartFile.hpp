#pragma once

#include <CoreError.hpp>
#include <WorldChart.hpp>

#include <functional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace dwe::assets {
class VirtualFileSystem;
}

namespace dwe::game::world_chart {

inline constexpr std::string_view ChartAsset = "world_map/chart";

// What one pack adds to the map. The first one is the game's own.
struct ChartLayer {
  std::string pack;
  WorldChart chart;
};

[[nodiscard]] core::Result<WorldChart> parseWorldChart(std::string_view yaml,
                                                       std::string_view context);

// What a chart's parts say of each other: every zone's main place, every place's zone, both ends of
// every road and every map's place are in it.
[[nodiscard]] core::Result<void> checkWorldChart(const WorldChart& chart);

// Puts a layer over a chart: what has the id of something already there replaces it.
[[nodiscard]] WorldChart withLayer(WorldChart chart, const WorldChart& layer);

// The layers of every mounted pack with a world_map/chart.yaml, in mount order. One that cannot be
// read is an error for the game's own and is left out, with a warning, for the others.
[[nodiscard]] core::Result<std::vector<ChartLayer>>
loadChartLayers(const assets::VirtualFileSystem& files);

// The chart of the game's own layer and of the others whose pack plays now. A layer that names
// something no active layer has is left out with a warning.
[[nodiscard]] WorldChart activeChart(std::span<const ChartLayer> layers,
                                     const std::function<bool(std::string_view)>& packActive);

} // namespace dwe::game::world_chart
