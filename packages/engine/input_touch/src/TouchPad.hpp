#pragma once

#include <PlatformEvents.hpp>

#include <string>
#include <string_view>

namespace dwe::input::touch {

inline constexpr platform::GamepadId TouchPadId = 0xFFFFFF00U;
inline constexpr std::string_view TouchPadName = "Touch controls";
inline constexpr int MaxMenuActions = 3;

// The event that connects the touch controls as a gamepad of their own.
[[nodiscard]] inline platform::Event touchPadConnected() {
  return platform::GamepadConnected{.id = TouchPadId,
                                    .family = platform::GamepadFamily::Touch,
                                    .name = std::string{TouchPadName}};
}

} // namespace dwe::input::touch
