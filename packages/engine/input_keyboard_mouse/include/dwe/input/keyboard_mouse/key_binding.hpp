#pragma once

#include <dwe/platform/events.hpp>

namespace dwe::input::keyboard_mouse {

struct KeyBinding {
  platform::KeyCode key;

  bool operator==(const KeyBinding&) const = default;
};

} // namespace dwe::input::keyboard_mouse
