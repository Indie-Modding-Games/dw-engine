#include "autotest/Controls.hpp"

#include <dwe/input/keys.hpp>

#include <algorithm>
#include <array>

namespace dwe::app {
namespace {

// Keys turn a direction into one of eight: a component counts past sin(22.5 degrees).
constexpr float KeyThreshold = 0.383F;

struct ActionControl {
  std::string_view action;
  platform::KeyCode key;
  platform::GamepadButton button;
};

constexpr std::array<ActionControl, 10> ActionControls{{
    {.action = "menu", .key = input::keys::Tab, .button = platform::GamepadButton::North},
    {.action = "pause", .key = input::keys::P, .button = platform::GamepadButton::Start},
    {.action = "confirm", .key = input::keys::Return, .button = platform::GamepadButton::South},
    {.action = "cancel", .key = input::keys::LeftCtrl, .button = platform::GamepadButton::East},
    {.action = "up", .key = input::keys::Up, .button = platform::GamepadButton::DpadUp},
    {.action = "down", .key = input::keys::Down, .button = platform::GamepadButton::DpadDown},
    {.action = "left", .key = input::keys::Left, .button = platform::GamepadButton::DpadLeft},
    {.action = "right", .key = input::keys::Right, .button = platform::GamepadButton::DpadRight},
    {.action = "tab_previous",
     .key = input::keys::Q,
     .button = platform::GamepadButton::LeftShoulder},
    {.action = "tab_next", .key = input::keys::E, .button = platform::GamepadButton::RightShoulder},
}};

// The keys that walk along a stick's direction, the walk key among them when asked.
std::vector<platform::KeyCode> keysFor(glm::vec2 stick, bool walk) {
  namespace keys = input::keys;
  std::vector<platform::KeyCode> wanted;
  if (stick.y > KeyThreshold) {
    wanted.push_back(keys::W);
  } else if (stick.y < -KeyThreshold) {
    wanted.push_back(keys::S);
  }
  if (stick.x > KeyThreshold) {
    wanted.push_back(keys::D);
  } else if (stick.x < -KeyThreshold) {
    wanted.push_back(keys::A);
  }
  if (walk) {
    wanted.push_back(keys::LeftShift);
  }
  return wanted;
}

} // namespace

void Controls::key(platform::KeyCode code, bool down, int afterTicks) {
  if (down) {
    keysDown_.push_back(code);
  } else {
    std::erase(keysDown_, code);
  }
  queue_.push(afterTicks, [code, down](std::vector<platform::Event>& events) {
    events.emplace_back(platform::KeyChanged{.key = code, .down = down, .repeat = false});
  });
}

void Controls::button(platform::GamepadButton pressed, bool down, int afterTicks) {
  queue_.push(afterTicks, [this, pressed, down](std::vector<platform::Event>&) {
    gamepad_.setButton(pressed, down);
  });
}

void Controls::axis(platform::GamepadAxis moved, float value) {
  queue_.push(
      0, [this, moved, value](std::vector<platform::Event>&) { gamepad_.setAxis(moved, value); });
}

void Controls::tap(AutotestDevice device, std::string_view action) {
  const auto control = std::ranges::find(ActionControls, action, &ActionControl::action);
  if (control == ActionControls.end()) {
    return;
  }
  if (device == AutotestDevice::Gamepad) {
    button(control->button, true);
    button(control->button, false, TapTicks);
  } else {
    key(control->key, true);
    key(control->key, false, TapTicks);
  }
  queue_.pause(TapTicks);
}

void Controls::clickAt(glm::vec2 window, platform::MouseButton pressed) {
  queue_.push(0, [window, pressed](std::vector<platform::Event>& events) {
    events.emplace_back(platform::MouseMoved{.x = window.x, .y = window.y});
    events.emplace_back(platform::MouseButtonChanged{.button = pressed, .down = true});
    events.emplace_back(platform::MouseButtonChanged{.button = pressed, .down = false});
  });
  queue_.pause(TapTicks);
}

void Controls::holdAt(glm::vec2 window, int ticks) {
  queue_.push(0, [window](std::vector<platform::Event>& events) {
    events.emplace_back(platform::MouseMoved{.x = window.x, .y = window.y});
    events.emplace_back(
        platform::MouseButtonChanged{.button = platform::MouseButton::Left, .down = true});
  });
  queue_.push(ticks, [](std::vector<platform::Event>& events) {
    events.emplace_back(
        platform::MouseButtonChanged{.button = platform::MouseButton::Left, .down = false});
  });
}

void Controls::hover(glm::vec2 window) {
  queue_.push(0, [window](std::vector<platform::Event>& events) {
    events.emplace_back(platform::MouseMoved{.x = window.x, .y = window.y});
  });
  queue_.pause(TapTicks);
}

void Controls::steer(AutotestDevice device, glm::vec2 stick, bool walk) {
  if (device == AutotestDevice::Gamepad) {
    constexpr float Change = 0.02F;
    if (glm::distance(stick, stick_) > Change) {
      stick_ = stick;
      axis(platform::GamepadAxis::LeftX, stick.x);
      // Down is positive on a gamepad's stick.
      axis(platform::GamepadAxis::LeftY, -stick.y);
    }
    if (walk != walkButtonDown_) {
      walkButtonDown_ = walk;
      button(platform::GamepadButton::RightShoulder, walk);
    }
    return;
  }
  const std::vector<platform::KeyCode> wanted = keysFor(stick, walk);
  for (const platform::KeyCode held : std::vector<platform::KeyCode>{keysDown_}) {
    if (std::ranges::find(wanted, held) == wanted.end()) {
      key(held, false);
    }
  }
  for (const platform::KeyCode code : wanted) {
    if (std::ranges::find(keysDown_, code) == keysDown_.end()) {
      key(code, true);
    }
  }
}

void Controls::releaseMovement() {
  for (const platform::KeyCode held : std::vector<platform::KeyCode>{keysDown_}) {
    key(held, false);
  }
  // Whichever device the route uses: a gamepad step may have held it.
  if (walkButtonDown_) {
    walkButtonDown_ = false;
    button(platform::GamepadButton::RightShoulder, false);
  }
  if (gamepad_.plugged() && (stick_.x != 0.0F || stick_.y != 0.0F)) {
    stick_ = glm::vec2{0.0F};
    axis(platform::GamepadAxis::LeftX, 0.0F);
    axis(platform::GamepadAxis::LeftY, 0.0F);
  }
}

} // namespace dwe::app
