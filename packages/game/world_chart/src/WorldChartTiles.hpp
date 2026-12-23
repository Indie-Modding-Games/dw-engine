#pragma once

#include <WorldChart.hpp>
#include <WorldChartView.hpp>

#include <string>
#include <vector>

namespace dwe::game::world_chart {

// A piece of a picture: its asset and the part of the chart it covers.
struct Tile {
  std::string image;
  Box box;
};

// The detailed tiles of a picture that the camera shows, with one more around when `margin` asks
// for them ahead of a drag; none below the picture's detail scale.
[[nodiscard]] std::vector<Tile> tilesOnScreen(const Picture& picture, const View& view,
                                              float margin = 0.0F);

} // namespace dwe::game::world_chart
