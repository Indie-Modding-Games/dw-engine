#pragma once

#include <CoreMath.hpp>
#include <MapInsects.hpp>

#include <cstdint>

namespace dwe::render {

// Where an insect is and how it holds its wings at one moment.
struct InsectPose {
  glm::vec2 pixel{0.0F};
  // Which way it looks on the floor, a whole vector: right, and towards the camera.
  glm::vec2 ahead{1.0F, 0.0F};
  // How high its wings are, in radians: 0 is flat.
  float raise = 0.0F;
  // 0 in the air to 1 sitting down.
  float sits = 0.0F;
};

// The insect `index` of a group after `seconds`: the same for everybody at the same time. It flies
// between places it chooses as it goes, so its way never comes round, and stays within reach.
[[nodiscard]] InsectPose insectAt(const assets::MapInsects& insects, std::int32_t index,
                                  double seconds);

} // namespace dwe::render
