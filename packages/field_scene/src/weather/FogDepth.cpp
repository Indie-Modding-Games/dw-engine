#include "weather/FogDepth.hpp"

#include <glm/common.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>

namespace dwe::app {

namespace {

glm::vec2 across(const std::array<glm::vec2, 4>& corners, glm::vec2 at) {
  const glm::vec2 top = glm::mix(corners[0], corners[1], at.x);
  const glm::vec2 bottom = glm::mix(corners[2], corners[3], at.x);
  return glm::mix(top, bottom, at.y);
}

} // namespace

std::optional<float> sceneryDepth(glm::vec2 pixel, std::optional<float> ground,
                                  std::span<const LayerRect> layers) {
  std::optional<float> nearest = ground;
  for (const LayerRect& layer : layers) {
    if (layer.contains(pixel) && layer.depth > 0.0F && (!nearest || layer.depth < *nearest)) {
      nearest = layer.depth;
    }
  }
  return nearest;
}

float fogReach(std::optional<float> depth, float nearest) {
  if (!depth || nearest <= 0.0F) {
    return 1.0F;
  }
  return std::clamp(std::log2(std::max(*depth, nearest) / nearest) / FogDoublings, 0.0F, 1.0F);
}

FogDepths fogDepths(std::size_t columns, std::size_t rows,
                    const std::function<float(glm::vec2)>& reachAt) {
  FogDepths depths{.columns = columns, .rows = rows, .reach = {}};
  if (columns == 0 || rows == 0) {
    return depths;
  }
  depths.reach.reserve((columns + 1) * (rows + 1));
  for (std::size_t row = 0; row <= rows; ++row) {
    for (std::size_t column = 0; column <= columns; ++column) {
      const glm::vec2 at{static_cast<float>(column) / static_cast<float>(columns),
                         static_cast<float>(row) / static_cast<float>(rows)};
      depths.reach.push_back(std::clamp(reachAt(at), 0.0F, 1.0F));
    }
  }
  return depths;
}

std::vector<WeatherQuad> depthFog(const WeatherQuad& fog, const FogDepths& depths) {
  if (depths.columns == 0 || depths.rows == 0 ||
      depths.reach.size() != (depths.columns + 1) * (depths.rows + 1)) {
    return {fog};
  }
  const float far = fog.cornerAlpha[0];
  const float near = fog.cornerAlpha[2];
  const auto vertex = [&](std::size_t column, std::size_t row) {
    return glm::vec2{static_cast<float>(column) / static_cast<float>(depths.columns),
                     static_cast<float>(row) / static_cast<float>(depths.rows)};
  };
  std::vector<WeatherQuad> cells;
  cells.reserve(depths.columns * depths.rows);
  for (std::size_t row = 0; row < depths.rows; ++row) {
    for (std::size_t column = 0; column < depths.columns; ++column) {
      WeatherQuad cell = fog;
      const std::array<std::array<std::size_t, 2>, 4> at{
          {{column, row}, {column + 1, row}, {column, row + 1}, {column + 1, row + 1}}};
      for (std::size_t corner = 0; corner < at.size(); ++corner) {
        const glm::vec2 place = vertex(at[corner][0], at[corner][1]);
        cell.corners[corner] = across(fog.corners, place);
        cell.uv[corner] = across(fog.uv, place);
        const float reach = depths.reach[(at[corner][1] * (depths.columns + 1)) + at[corner][0]];
        cell.cornerAlpha[corner] = glm::mix(near, far, reach);
      }
      cells.push_back(cell);
    }
  }
  return cells;
}

} // namespace dwe::app
