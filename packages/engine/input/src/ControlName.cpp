#include <ControlName.hpp>

#include <algorithm>
#include <array>
#include <format>
#include <iterator>
#include <utility>

#include "overloaded.hpp"

namespace dwe::input {

using platform::GamepadAxis;
using platform::GamepadButton;
using platform::KeyCode;
using platform::MouseButton;

namespace {

// USB HID usage ids of the keys whose names are not a single printed character.
struct NamedKey {
  KeyCode key;
  std::string_view name;
};

constexpr std::array NamedKeys{
    NamedKey{.key = 40, .name = "enter"},
    NamedKey{.key = 41, .name = "escape"},
    NamedKey{.key = 42, .name = "backspace"},
    NamedKey{.key = 43, .name = "tab"},
    NamedKey{.key = 44, .name = "space"},
    NamedKey{.key = 45, .name = "minus"},
    NamedKey{.key = 46, .name = "equals"},
    NamedKey{.key = 47, .name = "left_bracket"},
    NamedKey{.key = 48, .name = "right_bracket"},
    NamedKey{.key = 49, .name = "backslash"},
    NamedKey{.key = 51, .name = "semicolon"},
    NamedKey{.key = 52, .name = "apostrophe"},
    NamedKey{.key = 53, .name = "grave"},
    NamedKey{.key = 54, .name = "comma"},
    NamedKey{.key = 55, .name = "period"},
    NamedKey{.key = 56, .name = "slash"},
    NamedKey{.key = 57, .name = "caps_lock"},
    NamedKey{.key = 70, .name = "print_screen"},
    NamedKey{.key = 71, .name = "scroll_lock"},
    NamedKey{.key = 72, .name = "pause"},
    NamedKey{.key = 73, .name = "insert"},
    NamedKey{.key = 74, .name = "home"},
    NamedKey{.key = 75, .name = "page_up"},
    NamedKey{.key = 76, .name = "delete"},
    NamedKey{.key = 77, .name = "end"},
    NamedKey{.key = 78, .name = "page_down"},
    NamedKey{.key = 79, .name = "right"},
    NamedKey{.key = 80, .name = "left"},
    NamedKey{.key = 81, .name = "down"},
    NamedKey{.key = 82, .name = "up"},
    NamedKey{.key = 83, .name = "num_lock"},
    NamedKey{.key = 84, .name = "keypad_divide"},
    NamedKey{.key = 85, .name = "keypad_multiply"},
    NamedKey{.key = 86, .name = "keypad_minus"},
    NamedKey{.key = 87, .name = "keypad_plus"},
    NamedKey{.key = 88, .name = "keypad_enter"},
    NamedKey{.key = 99, .name = "keypad_period"},
    NamedKey{.key = 100, .name = "angle_bracket"},
    NamedKey{.key = 101, .name = "context_menu"},
    NamedKey{.key = 224, .name = "left_ctrl"},
    NamedKey{.key = 225, .name = "left_shift"},
    NamedKey{.key = 226, .name = "left_alt"},
    NamedKey{.key = 228, .name = "right_ctrl"},
    NamedKey{.key = 229, .name = "right_shift"},
    NamedKey{.key = 230, .name = "right_alt"},
    NamedKey{.key = 282, .name = "system_back"},
};

constexpr KeyCode FirstLetter = 4;
constexpr KeyCode LastLetter = 29;
constexpr KeyCode FirstDigit = 30; // 1; 0 comes after 9
constexpr KeyCode LastDigit = 39;
constexpr KeyCode FirstFunction = 58; // F1 to F12
constexpr KeyCode LastFunction = 69;
constexpr KeyCode FirstKeypadDigit = 89; // 1; 0 comes after 9
constexpr KeyCode LastKeypadDigit = 98;
constexpr KeyCode LastKey = 282;

constexpr std::array<std::string_view, platform::GamepadButtonCount> GamepadButtonNames{
    "south",
    "east",
    "west",
    "north",
    "back",
    "guide",
    "start",
    "left_stick_click",
    "right_stick_click",
    "left_shoulder",
    "right_shoulder",
    "dpad_up",
    "dpad_down",
    "dpad_left",
    "dpad_right",
};

constexpr std::array<std::string_view, platform::MouseButtonCount> MouseButtonNames{
    "left", "middle", "right", "back", "forward"};

struct NamedAxis {
  GamepadAxisBinding half;
  std::string_view name;
};

constexpr std::array NamedAxes{
    NamedAxis{.half = {.axis = GamepadAxis::LeftX, .direction = -1.0F}, .name = "left_stick_left"},
    NamedAxis{.half = {.axis = GamepadAxis::LeftX, .direction = 1.0F}, .name = "left_stick_right"},
    NamedAxis{.half = {.axis = GamepadAxis::LeftY, .direction = -1.0F}, .name = "left_stick_up"},
    NamedAxis{.half = {.axis = GamepadAxis::LeftY, .direction = 1.0F}, .name = "left_stick_down"},
    NamedAxis{.half = {.axis = GamepadAxis::RightX, .direction = -1.0F},
              .name = "right_stick_left"},
    NamedAxis{.half = {.axis = GamepadAxis::RightX, .direction = 1.0F},
              .name = "right_stick_right"},
    NamedAxis{.half = {.axis = GamepadAxis::RightY, .direction = -1.0F}, .name = "right_stick_up"},
    NamedAxis{.half = {.axis = GamepadAxis::RightY, .direction = 1.0F}, .name = "right_stick_down"},
    NamedAxis{.half = {.axis = GamepadAxis::LeftTrigger, .direction = 1.0F},
              .name = "left_trigger"},
    NamedAxis{.half = {.axis = GamepadAxis::RightTrigger, .direction = 1.0F},
              .name = "right_trigger"},
};

int digitOf(KeyCode key, KeyCode first, KeyCode last) {
  return key == last ? 0 : key - first + 1;
}

std::optional<KeyCode> keyNamed(std::string_view name) {
  for (KeyCode key = FirstLetter; key <= LastKey; ++key) {
    if (keyName(key) == name) {
      return key;
    }
  }
  return std::nullopt;
}

} // namespace

std::string keyName(KeyCode key) {
  if (key >= FirstLetter && key <= LastLetter) {
    return std::string(1, static_cast<char>('a' + (key - FirstLetter)));
  }
  if (key >= FirstDigit && key <= LastDigit) {
    return std::to_string(digitOf(key, FirstDigit, LastDigit));
  }
  if (key >= FirstFunction && key <= LastFunction) {
    return std::format("f{}", key - FirstFunction + 1);
  }
  if (key >= FirstKeypadDigit && key <= LastKeypadDigit) {
    return std::format("keypad_{}", digitOf(key, FirstKeypadDigit, LastKeypadDigit));
  }
  const auto named = std::ranges::find(NamedKeys, key, &NamedKey::key);
  return named == NamedKeys.end() ? std::string{} : std::string{named->name};
}

std::string_view gamepadButtonName(GamepadButton button) {
  return GamepadButtonNames[std::to_underlying(button)];
}

std::optional<GamepadButton> gamepadButtonNamed(std::string_view name) {
  const auto found = std::ranges::find(GamepadButtonNames, name);
  if (found == GamepadButtonNames.end()) {
    return std::nullopt;
  }
  return static_cast<GamepadButton>(std::distance(GamepadButtonNames.begin(), found));
}

std::string_view mouseButtonName(MouseButton button) {
  return MouseButtonNames[std::to_underlying(button)];
}

std::string_view axisName(GamepadAxis axis) {
  switch (axis) {
  case GamepadAxis::LeftX:
  case GamepadAxis::LeftY:
    return "left_stick";
  case GamepadAxis::RightX:
  case GamepadAxis::RightY:
    return "right_stick";
  case GamepadAxis::LeftTrigger:
    return "left_trigger";
  case GamepadAxis::RightTrigger:
    return "right_trigger";
  }
  return "left_stick";
}

std::string controlName(const Binding& binding) {
  return std::visit(
      Overloaded{
          [](const KeyBinding& key) {
            const std::string name = keyName(key.key);
            return std::format("{}{}", KeyPrefix, name.empty() ? std::to_string(key.key) : name);
          },
          [](const MouseBinding& mouse) {
            return std::format("{}{}", MousePrefix, mouseButtonName(mouse.button));
          },
          [](const GamepadButtonBinding& button) {
            return std::format("{}{}", GamepadPrefix, gamepadButtonName(button.button));
          },
          [](const GamepadAxisBinding& axis) {
            const auto named = std::ranges::find(NamedAxes, axis, &NamedAxis::half);
            return std::format("{}{}", GamepadPrefix,
                               named == NamedAxes.end() ? axisName(axis.axis) : named->name);
          },
      },
      binding);
}

std::optional<Binding> controlNamed(std::string_view name) {
  if (name.starts_with(KeyPrefix)) {
    return keyNamed(name.substr(KeyPrefix.size())).transform([](KeyCode key) -> Binding {
      return KeyBinding{key};
    });
  }
  if (name.starts_with(MousePrefix)) {
    const auto found = std::ranges::find(MouseButtonNames, name.substr(MousePrefix.size()));
    return found == MouseButtonNames.end()
               ? std::nullopt
               : std::optional<Binding>{MouseBinding{
                     static_cast<MouseButton>(std::distance(MouseButtonNames.begin(), found))}};
  }
  if (!name.starts_with(GamepadPrefix)) {
    return std::nullopt;
  }
  const std::string_view control = name.substr(GamepadPrefix.size());
  if (const auto button = gamepadButtonNamed(control)) {
    return GamepadButtonBinding{*button};
  }
  const auto axis = std::ranges::find(NamedAxes, control, &NamedAxis::name);
  return axis == NamedAxes.end() ? std::nullopt : std::optional<Binding>{axis->half};
}

} // namespace dwe::input
