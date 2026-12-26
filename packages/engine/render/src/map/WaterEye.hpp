#pragma once

#include <CoreMath.hpp>

namespace dwe::render {

class MapCamera;

// Where a background pixel is on a map's water, seen from the eye: units across and away.
struct WaterEye {
  glm::vec2 place{0.0F};
  float height = 1.0F;
  glm::vec3 first{0.0F};
  glm::vec3 across{0.0F};
  glm::vec3 down{0.0F};

  static WaterEye of(const MapCamera& camera, float level);
  [[nodiscard]] glm::vec3 ray(glm::vec2 pixel) const;
  [[nodiscard]] glm::vec2 on(glm::vec2 pixel) const;
};

} // namespace dwe::render
