#pragma once

#include <dwe/platform/events.hpp>

#include <array>

namespace dwe::input::gamepad {

struct PadState {
  platform::GamepadId id{};
  std::array<bool, platform::GamepadButtonCount> buttons{};
  std::array<float, platform::GamepadAxisCount> axes{};
};

} // namespace dwe::input::gamepad
