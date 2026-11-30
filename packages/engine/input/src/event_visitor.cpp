#include "event_visitor.hpp"

#include <dwe/input/gamepad/families.hpp>

namespace dwe::input {

using namespace platform;

void InputState::EventVisitor::operator()(const KeyChanged& key) const {
  if (key.repeat) {
    return;
  }
  state_.useKeyboardMouse();
  state_.keyboardMouse_.setKey(key.key, key.down);
  if (key.down) {
    state_.notePressed(KeyBinding{key.key}, false);
  }
}

void InputState::EventVisitor::operator()(const MouseButtonChanged& mouse) const {
  state_.useKeyboardMouse();
  state_.keyboardMouse_.setMouseButton(mouse.button, mouse.down);
  if (mouse.down) {
    state_.notePressed(MouseBinding{mouse.button}, true);
  }
}

void InputState::EventVisitor::operator()(const MouseMoved& moved) const {
  if (state_.keyboardMouse_.movePointer(moved)) {
    state_.useKeyboardMouse();
  }
}

void InputState::EventVisitor::operator()(const MouseWheelMoved& /*wheel*/) const {
  state_.useKeyboardMouse();
}

void InputState::EventVisitor::operator()(const FocusLost& /*lost*/) const {
  state_.keyboardMouse_.releaseAll();
  state_.gamepads_.releaseAll();
}

void InputState::EventVisitor::operator()(const GamepadConnected& connected) const {
  state_.gamepads_.connect(connected);
  if (gamepad::familyInfo(connected.family).usedOnConnect) {
    state_.useGamepad(connected.id);
  }
}

void InputState::EventVisitor::operator()(const GamepadDisconnected& disconnected) const {
  state_.gamepads_.disconnect(disconnected.id);
}

void InputState::EventVisitor::operator()(const GamepadButtonChanged& button) const {
  if (!state_.gamepads_.setButton(button)) {
    return;
  }
  state_.useGamepad(button.id);
  if (button.down) {
    state_.notePressed(GamepadButtonBinding{button.button}, false);
  }
}

void InputState::EventVisitor::operator()(const GamepadAxisMoved& axis) const {
  const auto move = state_.gamepads_.moveAxis(axis);
  if (!move) {
    return;
  }
  if (move->active) {
    state_.useGamepad(axis.id);
  }
  if (move->pressed) {
    state_.notePressed(*move->pressed, false);
  }
}

} // namespace dwe::input
