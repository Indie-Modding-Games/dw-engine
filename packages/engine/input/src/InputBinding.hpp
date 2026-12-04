#pragma once

#include <AxisBinding.hpp>
#include <ButtonBinding.hpp>
#include <KeyBinding.hpp>
#include <MouseBinding.hpp>

#include <variant>

namespace dwe::input {

using KeyBinding = keyboard_mouse::KeyBinding;
using MouseBinding = keyboard_mouse::MouseBinding;
using GamepadButtonBinding = gamepad::ButtonBinding;
using GamepadAxisBinding = gamepad::AxisBinding;

// One physical control that drives an action.
using Binding = std::variant<KeyBinding, MouseBinding, GamepadButtonBinding, GamepadAxisBinding>;

} // namespace dwe::input
