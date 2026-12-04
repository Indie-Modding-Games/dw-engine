#pragma once

#include <PlatformEvents.hpp>

#include <string>

namespace dwe::input::gamepad {

struct ConnectedGamepad {
  platform::GamepadId id;
  platform::GamepadFamily family;
  std::string name;
};

} // namespace dwe::input::gamepad
