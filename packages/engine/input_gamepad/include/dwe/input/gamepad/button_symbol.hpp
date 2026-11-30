#pragma once

#include <dwe/platform/events.hpp>

#include <string_view>

namespace dwe::input::gamepad {

// What a family prints on one of its buttons: a named symbol ("@menu") or a short text ("+").
struct ButtonSymbol {
  platform::GamepadButton button;
  std::string_view symbol;
};

} // namespace dwe::input::gamepad
