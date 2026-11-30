#pragma once

#include <dwe/platform/events.hpp>

namespace dwe::input::gamepad {

// One half of a gamepad axis: direction is 1 for the positive half (right, down, a pulled trigger)
// and -1 for the negative half.
struct AxisBinding {
  platform::GamepadAxis axis;
  float direction;

  bool operator==(const AxisBinding&) const = default;
};

} // namespace dwe::input::gamepad
