#pragma once

#include <dwe/core/math.hpp>
#include <dwe/input/touch/controls/control_kind.hpp>
#include <dwe/platform/events.hpp>

#include <cstddef>
#include <optional>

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
