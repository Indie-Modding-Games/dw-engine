#pragma once

#include <dwe/core/math.hpp>

namespace dwe::input::touch {

// The part of the window the buttons are laid out in, and the unit they are measured in.
struct LayoutFrame {
  glm::vec2 origin;
  float width;
  float height;
  float unit;
};

} // namespace dwe::input::touch
