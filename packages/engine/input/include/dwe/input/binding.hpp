#pragma once

#include <dwe/input/gamepad/axis_binding.hpp>
#include <dwe/input/gamepad/button_binding.hpp>
#include <dwe/input/keyboard_mouse/key_binding.hpp>
#include <dwe/input/keyboard_mouse/mouse_binding.hpp>

#include <variant>

namespace dwe::input {

using KeyBinding = keyboard_mouse::KeyBinding;
using MouseBinding = keyboard_mouse::MouseBinding;
using GamepadButtonBinding = gamepad::ButtonBinding;
using GamepadAxisBinding = gamepad::AxisBinding;

// One physical control that drives an action.
using Binding = std::variant<KeyBinding, MouseBinding, GamepadButtonBinding, GamepadAxisBinding>;

} // namespace dwe::input
