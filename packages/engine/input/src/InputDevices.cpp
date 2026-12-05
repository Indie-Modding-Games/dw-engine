#include <InputDevices.hpp>

namespace dwe::input {

void InputDevices::useKeyboardMouse() {
  if (!touchScreen_) {
    lastDevice_ = DeviceKind::KeyboardMouse;
  }
}

void InputDevices::useGamepad(platform::GamepadId id) {
  lastDevice_ = DeviceKind::Gamepad;
  gamepads_.use(id);
}

} // namespace dwe::input
