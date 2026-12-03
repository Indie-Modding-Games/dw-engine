#pragma once

#include <dwe/input/gamepad/button_symbol.hpp>
#include <dwe/input/gamepad/face_style.hpp>
#include <dwe/platform/events.hpp>

#include <span>
#include <string_view>

namespace dwe::input::gamepad {

// Everything the engine knows about a family of gamepads
// (apps/docs/modules/engine/input_gamepad.md).
struct FamilyInfo {
  platform::GamepadFamily family;
  std::string_view id;
  std::string_view label;
  FaceStyle faceStyle;
  char stickClickMark;
  bool usedOnConnect;
  std::span<const ButtonSymbol> buttonSymbols;
};

} // namespace dwe::input::gamepad
