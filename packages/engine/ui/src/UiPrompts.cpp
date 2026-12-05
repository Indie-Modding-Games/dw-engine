#include <GamepadFamilies.hpp>
#include <InputActionIds.hpp>
#include <UiGlyphArt.hpp>
#include <UiPrompts.hpp>

#include <algorithm>
#include <array>
#include <cctype>
#include <format>
#include <optional>
#include <string_view>
#include <utility>
#include <variant>

#include "prompts/ControlNames.hpp"

namespace dwe::ui {
namespace {

using platform::GamepadAxis;
using platform::GamepadButton;
using platform::GamepadFamily;
using platform::KeyCode;
using platform::MouseButton;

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
    NamedKey{.key = 88, .name = "keypad_enter"},
    NamedKey{.key = 224, .name = "left_ctrl"},
    NamedKey{.key = 225, .name = "left_shift"},
    NamedKey{.key = 226, .name = "left_alt"},
    NamedKey{.key = 228, .name = "right_ctrl"},
    NamedKey{.key = 229, .name = "right_shift"},
    NamedKey{.key = 230, .name = "right_alt"},
};

// The HID ranges of letters, digits and function keys.
constexpr KeyCode FirstLetter = 4;
constexpr KeyCode LastLetter = 29;
constexpr KeyCode FirstDigit = 30; // 1; 0 comes after 9
constexpr KeyCode LastDigit = 39;
constexpr KeyCode FirstFunction = 58; // F1 to F12
constexpr KeyCode LastFunction = 69;

// Where the labels are among the texts (localization/<language>/prompt).
constexpr std::string_view LabelKeyPrefix = "prompt.";
constexpr std::string_view FamilyKeyPrefix = "prompt.family.";
constexpr char ControlSeparator = ':';
constexpr char KeySeparator = '.';

std::string_view mouseButtonName(MouseButton button) {
  switch (button) {
  case MouseButton::Left:
    return "left";
  case MouseButton::Middle:
    return "middle";
  case MouseButton::Right:
    return "right";
  case MouseButton::Back:
    return "back";
  case MouseButton::Forward:
    return "forward";
  }
  return "left";
}

// The control names of the gamepad buttons, in GamepadButton's order.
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

std::string_view gamepadButtonName(GamepadButton button) {
  return GamepadButtonNames[std::to_underlying(button)];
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

// A key that shows as its own name in capitals when the labels do not name it: a letter, a digit or
// F1 to F12.
bool printsItself(std::string_view key) {
  if (key.size() == 1) {
    return std::isalnum(static_cast<unsigned char>(key.front())) != 0;
  }
  return key.size() <= 3 && key.front() == 'f' && std::ranges::all_of(key.substr(1), [](char c) {
           return std::isdigit(static_cast<unsigned char>(c)) != 0;
         });
}

std::string capitals(std::string_view text) {
  std::string upper{text};
  for (char& c : upper) {
    c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
  }
  return upper;
}

// The key of a control's label: "key:enter" is prompt.key.enter.
std::string labelKey(std::string_view control) {
  std::string key = std::format("{}{}", LabelKeyPrefix, control);
  std::ranges::replace(key, ControlSeparator, KeySeparator);
  return key;
}

} // namespace

std::optional<GamepadButton> gamepadButtonNamed(std::string_view name) {
  const auto found = std::ranges::find(GamepadButtonNames, name);
  if (found == GamepadButtonNames.end()) {
    return std::nullopt;
  }
  return static_cast<GamepadButton>(std::distance(GamepadButtonNames.begin(), found));
}

std::string controlLabel(std::string_view control, GamepadFamily family,
                         const localization::Catalog& texts) {
  if (control.starts_with(GamepadPrefix)) {
    const std::string_view button = control.substr(GamepadPrefix.size());
    // The family's own wording first, then the generic one: a family without a label for a button
    // (the touch menu's "back") never shows the raw control id.
    for (const std::string_view name :
         {gamepadFamilyName(family), gamepadFamilyName(GamepadFamily::Generic)}) {
      if (auto found =
              texts.find(std::format("{}{}{}{}", FamilyKeyPrefix, name, KeySeparator, button))) {
        return localization::formatText(*found, {});
      }
    }
  }
  if (auto found = texts.find(labelKey(control))) {
    return localization::formatText(*found, {});
  }
  if (control.starts_with(KeyPrefix) && printsItself(control.substr(KeyPrefix.size()))) {
    return capitals(control.substr(KeyPrefix.size()));
  }
  if (control.starts_with(GamepadPrefix)) {
    // No text in any catalog: the button's name, readable, rather than "gamepad:back".
    std::string name{control.substr(GamepadPrefix.size())};
    std::ranges::replace(name, '_', ' ');
    return name;
  }
  return std::string{control};
}

std::string keyControl(KeyCode key) {
  if (key >= FirstLetter && key <= LastLetter) {
    return std::format("{}{}", KeyPrefix, static_cast<char>('a' + (key - FirstLetter)));
  }
  if (key >= FirstDigit && key <= LastDigit) {
    return std::format("{}{}", KeyPrefix, key == LastDigit ? 0 : key - FirstDigit + 1);
  }
  if (key >= FirstFunction && key <= LastFunction) {
    return std::format("{}f{}", KeyPrefix, key - FirstFunction + 1);
  }
  for (const NamedKey& named : NamedKeys) {
    if (named.key == key) {
      return std::format("{}{}", KeyPrefix, named.name);
    }
  }
  return std::format("{}{}", KeyPrefix, key);
}

std::string gamepadButtonControl(GamepadButton button) {
  return std::format("{}{}", GamepadPrefix, gamepadButtonName(button));
}

std::string_view gamepadFamilyName(GamepadFamily family) {
  return input::gamepad::familyInfo(family).id;
}

namespace {

// The modifiers a keyboard has on both sides. An action bound to both keys of a pair (cancel's
// Ctrls, walk's Shifts) names the pair, as the player knows it: "key:ctrl", not the left one.
struct ModifierPair {
  KeyCode left;
  KeyCode right;
  std::string_view control;
};
constexpr std::array ModifierPairs{
    ModifierPair{.left = 224, .right = 228, .control = "key:ctrl"},
    ModifierPair{.left = 225, .right = 229, .control = "key:shift"},
    ModifierPair{.left = 226, .right = 230, .control = "key:alt"},
};

bool bindsKey(const input::ActionMap& map, std::string_view action, KeyCode key) {
  return std::ranges::any_of(map.bindings(action), [key](const input::Binding& binding) {
    const auto* bound = std::get_if<input::KeyBinding>(&binding);
    return bound != nullptr && bound->key == key;
  });
}

std::string keyPromptControl(const input::ActionMap& map, std::string_view action, KeyCode key) {
  for (const ModifierPair& pair : ModifierPairs) {
    if ((key == pair.left && bindsKey(map, action, pair.right)) ||
        (key == pair.right && bindsKey(map, action, pair.left))) {
      return std::string{pair.control};
    }
  }
  return keyControl(key);
}

} // namespace

std::string promptControl(const input::ActionMap& map, input::DeviceKind device,
                          std::string_view action) {
  // A key named for itself ("key:enter"): a text field's keys, which no action binds.
  if (action.starts_with(KeyPrefix)) {
    return device == input::DeviceKind::KeyboardMouse ? std::string{action} : std::string{};
  }
  std::string fallback;
  for (const input::Binding& binding : map.bindings(action)) {
    if (device == input::DeviceKind::KeyboardMouse) {
      if (const auto* key = std::get_if<input::KeyBinding>(&binding)) {
        return keyPromptControl(map, action, key->key);
      }
      if (const auto* mouse = std::get_if<input::MouseBinding>(&binding);
          mouse != nullptr && fallback.empty()) {
        fallback = std::format("mouse:{}", mouseButtonName(mouse->button));
      }
    } else {
      if (const auto* button = std::get_if<input::GamepadButtonBinding>(&binding)) {
        return gamepadButtonControl(button->button);
      }
      if (const auto* axis = std::get_if<input::GamepadAxisBinding>(&binding);
          axis != nullptr && fallback.empty()) {
        fallback = std::format("{}{}", GamepadPrefix, axisName(axis->axis));
      }
    }
  }
  return fallback;
}

std::string promptLabel(const input::ActionMap& map, input::DeviceKind device, GamepadFamily family,
                        std::string_view action, const localization::Catalog& texts) {
  const std::string control = promptControl(map, device, action);
  return control.empty() ? std::string{} : controlLabel(control, family, texts);
}

} // namespace dwe::ui
