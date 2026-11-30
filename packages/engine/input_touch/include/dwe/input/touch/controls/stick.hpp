#pragma once

#include <dwe/core/math.hpp>

namespace dwe::input::touch {

struct Stick {
  bool active = false;
  glm::vec2 center{0.0F};
  glm::vec2 knob{0.0F};
  float radius = 0.0F;
};

} // namespace dwe::input::touch
