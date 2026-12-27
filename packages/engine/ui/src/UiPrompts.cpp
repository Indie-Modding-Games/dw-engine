#include <ControlName.hpp>
#include <ControlRebinding.hpp>
#include <GamepadFamilies.hpp>
#include <UiPrompts.hpp>

#include <algorithm>
#include <array>
#include <cctype>
#include <format>
#include <optional>
#include <string_view>
#include <utility>
#include <variant>
#include <vector>

namespace dwe::ui {
namespace {

using input::GamepadPrefix;
using input::KeyPrefix;
using platform::GamepadButton;
using platform::GamepadFamily;
using platform::KeyCode;

// Where the labels are among the texts (localization/<language>/prompt).
constexpr std::string_view LabelKeyPrefix = "prompt.";
constexpr std::string_view FamilyKeyPrefix = "prompt.family.";
constexpr char ControlSeparator = ':';
constexpr char KeySeparator = '.';
// A control named for itself, on whatever device is in use (the controls page).
constexpr std::string_view ControlPrefix = "control:";
constexpr std::string_view KeypadPrefix = "keypad_";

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

std::string_view afterPrefix(std::string_view control, std::string_view prefix) {
  return control.starts_with(prefix) ? control.substr(prefix.size()) : std::string_view{};
}

// What a key of the number pad types: "7", "+".
std::string_view keypadCharacter(std::string_view key) {
  constexpr std::array<std::pair<std::string_view, std::string_view>, 5> Signs{
      {{"plus", "+"}, {"minus", "-"}, {"multiply", "*"}, {"divide", "/"}, {"period", "."}}};
  const auto* const sign =
      std::ranges::find(Signs, key, &std::pair<std::string_view, std::string_view>::first);
  return sign == Signs.end() ? key : sign->second;
}

// The key of a control's label: "key:enter" is prompt.key.enter.
std::string labelKey(std::string_view control) {
  std::string key = std::format("{}{}", LabelKeyPrefix, control);
  std::ranges::replace(key, ControlSeparator, KeySeparator);
  return key;
}

} // namespace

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
  if (const std::string_view key = afterPrefix(control, KeyPrefix); key.starts_with(KeypadPrefix)) {
    if (auto found = texts.find("prompt.key.keypad")) {
      const std::string_view typed = keypadCharacter(key.substr(KeypadPrefix.size()));
      return localization::formatText(*found, std::array{localization::TextArgument{
                                                  .name = "key", .value = std::string{typed}}});
    }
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
  return input::controlName(input::KeyBinding{key});
}

std::string gamepadButtonControl(GamepadButton button) {
  return input::controlName(input::GamepadButtonBinding{button});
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

// A stick's four directions are one control to the prompts.
std::string shownControl(const input::Binding& control) {
  if (const auto* axis = std::get_if<input::GamepadAxisBinding>(&control)) {
    return std::format("{}{}", GamepadPrefix, input::axisName(axis->axis));
  }
  return input::controlName(control);
}

} // namespace

std::string promptControl(const input::ActionMap& map, input::DeviceKind device,
                          std::string_view action) {
  if (action.starts_with(ControlPrefix)) {
    const std::string_view name = action.substr(ControlPrefix.size());
    const std::optional<input::Binding> control = input::controlNamed(name);
    return control ? shownControl(*control) : std::string{name};
  }
  // A key named for itself ("key:enter"): a text field's keys, which no action binds.
  if (action.starts_with(KeyPrefix)) {
    return device == input::DeviceKind::KeyboardMouse ? std::string{action} : std::string{};
  }
  const std::vector<input::Binding> controls =
      input::bindingsOf(map, action,
                        device == input::DeviceKind::Gamepad ? input::ControlSide::Gamepad
                                                             : input::ControlSide::KeyboardMouse);
  if (controls.empty()) {
    return {};
  }
  if (const auto* key = std::get_if<input::KeyBinding>(&controls.front())) {
    return keyPromptControl(map, action, key->key);
  }
  return shownControl(controls.front());
}

std::string promptLabel(const input::ActionMap& map, input::DeviceKind device, GamepadFamily family,
                        std::string_view action, const localization::Catalog& texts) {
  const std::string control = promptControl(map, device, action);
  return control.empty() ? std::string{} : controlLabel(control, family, texts);
}

} // namespace dwe::ui
