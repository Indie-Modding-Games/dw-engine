#pragma once

#include <cstdint>

namespace dwe::input {

// The kind of device the player used last. It decides which button prompts the game shows.
enum class DeviceKind : std::uint8_t { KeyboardMouse, Gamepad };

} // namespace dwe::input
