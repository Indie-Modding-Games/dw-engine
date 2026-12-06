#pragma once

#include <CoreMath.hpp>
#include <PlatformEvents.hpp>

#include <cstddef>
#include <optional>

#include "controls/ControlKind.hpp"

namespace dwe::input::touch {

// A control as the layout places it, in window pixels.
struct ControlShape {
  ControlKind kind;
  std::optional<platform::GamepadButton> button;
  glm::vec4 tint;
  std::size_t slot = 0;
  glm::vec2 size;
  glm::vec2 fieldCenter;
  glm::vec2 menuCenter;
};

} // namespace dwe::input::touch
