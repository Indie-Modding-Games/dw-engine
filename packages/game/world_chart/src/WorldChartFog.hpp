#pragma once

#include <WorldChart.hpp>
#include <WorldChartRoads.hpp>

#include <cstdint>
#include <vector>

namespace dwe::game::world_chart {

// How much mist lies over each spot of the chart, 0 to 255, in rows from the top.
struct FogMask {
  Box box;
  std::uint32_t width = 0;
  std::uint32_t height = 0;
  std::vector<std::uint8_t> cover;

  [[nodiscard]] std::uint8_t at(glm::vec2 point) const;
};

inline constexpr float FogTexelsPerUnit = 4.0F;

// The mist over the zones the player has not been to: thinner over those he can walk to from here,
// soft at the edges and pushed back by the ones he knows.
[[nodiscard]] FogMask fogOver(const WorldChart& chart, const Known& known);

} // namespace dwe::game::world_chart
