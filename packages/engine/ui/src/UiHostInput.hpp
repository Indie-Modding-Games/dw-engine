#pragma once

#include <UiPromptGlyph.hpp>

#include <cstdint>
#include <string>
#include <string_view>

namespace dwe::ui {

enum class UiDevice : std::uint8_t { KeyboardMouse, Gamepad };

// The device the player used last and, for a gamepad, the id of its family ("xbox", "generic").
struct DeviceInUse {
  UiDevice device = UiDevice::KeyboardMouse;
  std::string_view family;

  bool operator==(const DeviceInUse&) const = default;
};

// The player's actions in the current logic tick (input/actions.yaml ids).
class ActionInput {
public:
  ActionInput() = default;
  ActionInput(const ActionInput&) = delete;
  ActionInput& operator=(const ActionInput&) = delete;
  ActionInput(ActionInput&&) = delete;
  ActionInput& operator=(ActionInput&&) = delete;
  virtual ~ActionInput() = default;

  [[nodiscard]] virtual bool isDown(std::string_view action) const = 0;
  [[nodiscard]] virtual bool wasPressed(std::string_view action) const = 0;
};

// The player's input as of the last tick the app gave the UI: the actions, the device in use and
// the button prompts of its controls.
class HostInput : public ActionInput {
public:
  [[nodiscard]] virtual DeviceInUse deviceInUse() const = 0;
  // The label and the glyph of the control that triggers an action on the device in use.
  [[nodiscard]] virtual std::string promptLabel(std::string_view action) const = 0;
  [[nodiscard]] virtual PromptGlyph promptGlyph(std::string_view action) const = 0;
};

} // namespace dwe::ui
