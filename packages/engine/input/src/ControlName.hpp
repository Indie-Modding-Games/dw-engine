#pragma once

#include <InputBinding.hpp>
#include <PlatformEvents.hpp>

#include <optional>
#include <string>
#include <string_view>

namespace dwe::input {

// How a control is written: "key:enter", "mouse:middle", "gamepad:south", "gamepad:left_trigger",
// "gamepad:left_stick_up". The prompts and the settings file use the same names.
inline constexpr std::string_view KeyPrefix = "key:";
inline constexpr std::string_view MousePrefix = "mouse:";
inline constexpr std::string_view GamepadPrefix = "gamepad:";

[[nodiscard]] std::string controlName(const Binding& binding);
// Nothing for a name this version does not know.
[[nodiscard]] std::optional<Binding> controlNamed(std::string_view name);

// The key's own name ("enter", "a", "f5", "keypad_7"); empty for a key without one.
[[nodiscard]] std::string keyName(platform::KeyCode key);
[[nodiscard]] std::string_view gamepadButtonName(platform::GamepadButton button);
[[nodiscard]] std::optional<platform::GamepadButton> gamepadButtonNamed(std::string_view name);
[[nodiscard]] std::string_view mouseButtonName(platform::MouseButton button);
// Without the side a stick is pushed to: "left_stick", "right_trigger".
[[nodiscard]] std::string_view axisName(platform::GamepadAxis axis);

} // namespace dwe::input
