#include "event_visitor.hpp"

#include <GamepadFamilies.hpp>

#include <algorithm>

namespace dwe::input {

using namespace platform;

void InputEventVisitor::operator()(const KeyChanged& key) const {
  if (key.repeat) {
    return;
  }
  state_.devices_.useKeyboardMouse();
  state_.keyboardMouse_.setKey(key.key, key.down);
  if (key.down) {
    notePressed(state_.controls_.player(), KeyBinding{key.key}, false);
  }
}

void InputEventVisitor::operator()(const MouseButtonChanged& mouse) const {
  state_.devices_.useKeyboardMouse();
  state_.keyboardMouse_.setMouseButton(mouse.button, mouse.down);
  if (mouse.down) {
    notePressed(state_.controls_.player(), MouseBinding{mouse.button}, true);
  }
}

void InputEventVisitor::operator()(const MouseMoved& moved) const {
  if (state_.keyboardMouse_.movePointer(moved)) {
    state_.devices_.useKeyboardMouse();
  }
}

void InputEventVisitor::operator()(const MouseWheelMoved& /*wheel*/) const {
  state_.devices_.useKeyboardMouse();
}

void InputEventVisitor::operator()(const FocusLost& /*lost*/) const {
  state_.keyboardMouse_.releaseAll();
  state_.devices_.pads().releaseAll();
}

void InputEventVisitor::operator()(const GamepadConnected& connected) const {
  state_.devices_.pads().connect(connected);
  if (gamepad::familyInfo(connected.family).usedOnConnect) {
    state_.devices_.useGamepad(connected.id);
  }
}

void InputEventVisitor::operator()(const GamepadDisconnected& disconnected) const {
  state_.devices_.pads().disconnect(disconnected.id);
}

void InputEventVisitor::operator()(const GamepadButtonChanged& button) const {
  if (!state_.devices_.pads().setButton(button)) {
    return;
  }
  state_.devices_.useGamepad(button.id);
  if (button.down) {
    notePressed(padMap(button.id), GamepadButtonBinding{button.button}, false);
  }
}

void InputEventVisitor::operator()(const GamepadAxisMoved& axis) const {
  const auto move = state_.devices_.pads().moveAxis(axis);
  if (!move) {
    return;
  }
  if (move->active) {
    state_.devices_.useGamepad(axis.id);
  }
  if (move->pressed) {
    notePressed(padMap(axis.id), *move->pressed, false);
  }
}

const ActionMap& InputEventVisitor::padMap(GamepadId id) const {
  const bool touch = std::ranges::any_of(
      state_.devices_.pads().connected(), [id](const gamepad::ConnectedGamepad& pad) {
        return pad.id == id && pad.family == platform::GamepadFamily::Touch;
      });
  return touch ? state_.controls_.touch() : state_.controls_.player();
}

void InputEventVisitor::notePressed(const ActionMap& map, const Binding& changed,
                                    bool byMouse) const {
  state_.presses_.note(map, changed, byMouse);
}

} // namespace dwe::input
