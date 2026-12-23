#include <WorldChartTiles.hpp>

#include <format>

namespace dwe::game::world_chart {

std::vector<Tile> tilesOnScreen(const Picture& picture, const View& view, float margin) {
  std::vector<Tile> tiles;
  if (picture.columns == 0 || view.scale < picture.detailScale) {
    return tiles;
  }
  const glm::vec2 size = picture.box.size() / glm::vec2{picture.columns, picture.rows};
  Box seen = view.visible();
  seen.min -= size * margin;
  seen.max += size * margin;
  for (std::uint32_t row = 0; row < picture.rows; ++row) {
    for (std::uint32_t column = 0; column < picture.columns; ++column) {
      const glm::vec2 min = picture.box.min + (size * glm::vec2{column, row});
      const Box box{.min = min, .max = min + size};
      if (box.overlaps(seen)) {
        tiles.push_back({.image = std::format("{}_{}_{}", picture.image, column, row), .box = box});
      }
    }
  }
  return tiles;
}

} // namespace dwe::game::world_chart
