#pragma once

#include <PlatformEvents.hpp>

#include <optional>
#include <string_view>

namespace dwe::ui {

// How a control is written (UiPrompts.hpp: promptControl): "key:enter", "gamepad:south",
// "mouse:left".
inline constexpr std::string_view KeyPrefix = "key:";
inline constexpr std::string_view GamepadPrefix = "gamepad:";
inline constexpr std::string_view MousePrefix = "mouse:";

// The pad button a control names after GamepadPrefix: "south" is GamepadButton::South.
[[nodiscard]] std::optional<platform::GamepadButton> gamepadButtonNamed(std::string_view name);

} // namespace dwe::ui
