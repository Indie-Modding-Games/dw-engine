#pragma once

#include <DeviceKind.hpp>
#include <Gamepads.hpp>
#include <InputConnectedGamepad.hpp>
#include <PlatformEvents.hpp>

#include <vector>

namespace dwe::input {

// Which device the player used last and the gamepads that are connected: what the prompts show.
class InputDevices {
public:
  // deadzone is the part of each stick half, from the center, that is ignored.
  explicit InputDevices(float deadzone) : gamepads_{deadzone} {}

  [[nodiscard]] DeviceKind lastDevice() const { return lastDevice_; }

  // The family of the gamepad used last; meaningful when lastDevice() is Gamepad.
  [[nodiscard]] platform::GamepadFamily lastGamepadFamily() const { return gamepads_.lastFamily(); }

  [[nodiscard]] const std::vector<ConnectedGamepad>& gamepads() const {
    return gamepads_.connected();
  }

  // True during the tick in which a gamepad was disconnected, so the game can pause.
  [[nodiscard]] bool gamepadLost() const { return gamepads_.lost(); }

  // On a touch screen the system's keys and pointer never switch the prompts to the keyboard.
  void setTouchScreen(bool on) { touchScreen_ = on; }

  void useKeyboardMouse();
  void useGamepad(platform::GamepadId id);

  [[nodiscard]] gamepad::Gamepads& pads() { return gamepads_; }
  [[nodiscard]] const gamepad::Gamepads& pads() const { return gamepads_; }

private:
  gamepad::Gamepads gamepads_;
  DeviceKind lastDevice_ = DeviceKind::KeyboardMouse;
  bool touchScreen_ = false;
};

} // namespace dwe::input
