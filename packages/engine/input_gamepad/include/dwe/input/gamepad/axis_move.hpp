#pragma once

#include <dwe/input/gamepad/axis_binding.hpp>

#include <optional>

namespace dwe::input::gamepad {

// What a known pad's axis move did: whether it left the deadzone, and the half it pressed.
struct AxisMove {
  bool active;
  std::optional<AxisBinding> pressed;
};

} // namespace dwe::input::gamepad
