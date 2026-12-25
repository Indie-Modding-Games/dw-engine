#pragma once

#include <ButtonSymbol.hpp>
#include <FaceStyle.hpp>
#include <PlatformEvents.hpp>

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
  std::string_view leftTrigger;
  std::string_view rightTrigger;
  bool usedOnConnect;
  std::span<const ButtonSymbol> buttonSymbols;
};

} // namespace dwe::input::gamepad
