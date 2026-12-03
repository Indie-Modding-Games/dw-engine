#pragma once

#include <cstdint>

namespace dwe::input::gamepad {

// How a family of gamepads marks its four face buttons (apps/docs/modules/engine/input_gamepad.md).
enum class FaceStyle : std::uint8_t { Letters, Shapes, Positions };

} // namespace dwe::input::gamepad
