#include <dwe/input/keyboard_mouse/keyboard_mouse.hpp>

#include <cmath>
#include <utility>

namespace dwe::input::keyboard_mouse {

using namespace platform;

namespace {

// In pixels: a shorter travel is a report of where the pointer already was.
constexpr float MinPointerTravel = 2.0F;

} // namespace

void KeyboardMouse::setKey(KeyCode key, bool down) {
  if (down) {
    keysDown_.insert(key);
  } else {
    keysDown_.erase(key);
  }
}

void KeyboardMouse::setMouseButton(MouseButton button, bool down) {
  mouseButtons_[std::to_underlying(button)] = down;
}

bool KeyboardMouse::movePointer(const MouseMoved& moved) {
  const bool travelled =
      pointer_ && std::hypot(moved.x - pointer_->x, moved.y - pointer_->y) >= MinPointerTravel;
  pointer_ = moved;
  pointerMoved_ = pointerMoved_ || travelled;
  return travelled;
}

void KeyboardMouse::notePointer(const MouseMoved& moved) {
  pointer_ = moved;
}

void KeyboardMouse::releaseAll() {
  keysDown_.clear();
  mouseButtons_.fill(false);
}

void KeyboardMouse::endTick() {
  pointerMoved_ = false;
}

float KeyboardMouse::value(const KeyBinding& binding) const {
  return keysDown_.contains(binding.key) ? 1.0F : 0.0F;
}

float KeyboardMouse::value(const MouseBinding& binding) const {
  return mouseButtons_[std::to_underlying(binding.button)] ? 1.0F : 0.0F;
}

} // namespace dwe::input::keyboard_mouse
