#pragma once

#include <dwe/core/math.hpp>
#include <dwe/input/touch/controls/control_kind.hpp>
#include <dwe/platform/events.hpp>

#include <cstddef>
#include <optional>

namespace dwe::input::touch {

struct Control {
  ControlKind kind;
  // The pad button it stands for; none for a menu action (setMenuActions says) or a fan item.
  std::optional<platform::GamepadButton> button;
  glm::vec2 position;
  glm::vec2 size;
  glm::vec4 tint;
  // Its place in its group: the menu's actions, or the fan (FanCommands).
  std::size_t slot = 0;
  bool pressed = false;
  // 0..1, follows `pressed` smoothly.
  float glow = 0.0F;
  std::optional<platform::GamepadButton> menuButtonHeld{};
};

} // namespace dwe::input::touch
