#pragma once

#include <dwe/platform/events.hpp>

namespace dwe::input::keyboard_mouse {

struct MouseBinding {
  platform::MouseButton button;

  bool operator==(const MouseBinding&) const = default;
};

} // namespace dwe::input::keyboard_mouse
