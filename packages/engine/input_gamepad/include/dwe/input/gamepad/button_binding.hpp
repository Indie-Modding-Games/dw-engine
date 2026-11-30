#pragma once

#include <dwe/platform/events.hpp>

namespace dwe::input::gamepad {

struct ButtonBinding {
  platform::GamepadButton button;

  bool operator==(const ButtonBinding&) const = default;
};

} // namespace dwe::input::gamepad
