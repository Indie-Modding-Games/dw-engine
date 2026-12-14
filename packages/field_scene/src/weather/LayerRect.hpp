#pragma once

#include <glm/vec2.hpp>

namespace dwe::app {

// A depth layer of the background as the weather sees it: its rectangle in background pixels and
// its view depth (render::DepthLayerQuad).
struct LayerRect {
  glm::vec2 from{0.0F};
  glm::vec2 to{0.0F};
  float depth = 0.0F;

  [[nodiscard]] bool contains(glm::vec2 pixel) const {
    return pixel.x >= from.x && pixel.x < to.x && pixel.y >= from.y && pixel.y < to.y;
  }
};

} // namespace dwe::app
