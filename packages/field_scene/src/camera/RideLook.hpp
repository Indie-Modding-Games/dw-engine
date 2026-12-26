#pragma once

#include <glm/vec3.hpp>

#include <cmath>

namespace dwe::app {

// How far the camera looks ahead of a ridden figure: halfway to the place it would go, so that both
// show. It eases there and back.
class RideLook {
public:
  static constexpr double PerSecond = 5.0;

  // Moves toward `ahead` over `seconds` and returns where it is.
  glm::vec3 settle(glm::vec3 ahead, double seconds) {
    shift_ += (ahead - shift_) * static_cast<float>(1.0 - std::exp(-PerSecond * seconds));
    return shift_;
  }
  // At once: a map just entered looks at the player.
  void reset() { shift_ = glm::vec3{0.0F}; }

private:
  glm::vec3 shift_{0.0F};
};

} // namespace dwe::app
