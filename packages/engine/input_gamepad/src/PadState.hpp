#pragma once

#include <PlatformEvents.hpp>

#include <array>

namespace dwe::input::gamepad {

struct PadState {
  platform::GamepadId id{};
  // The game's own buttons on a touch screen, not a pad in the player's hands.
  bool touch = false;
  std::array<bool, platform::GamepadButtonCount> buttons{};
  std::array<float, platform::GamepadAxisCount> axes{};
};

} // namespace dwe::input::gamepad
