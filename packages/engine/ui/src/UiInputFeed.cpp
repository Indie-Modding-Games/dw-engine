#include <UiInputFeed.hpp>
#include <UiPrompts.hpp>

namespace dwe::ui {

void InputFeed::bind(const input::InputState& state) {
  state_ = &state;
  device_ = state.devices().lastDevice();
  family_ = state.devices().lastGamepadFamily();
}

bool InputFeed::isDown(std::string_view action) const {
  return state_ != nullptr && state_->isDown(action);
}

bool InputFeed::wasPressed(std::string_view action) const {
  return state_ != nullptr && state_->wasPressed(action);
}

DeviceInUse InputFeed::deviceInUse() const {
  return {.device =
              device_ == input::DeviceKind::Gamepad ? UiDevice::Gamepad : UiDevice::KeyboardMouse,
          .family = gamepadFamilyName(family_)};
}

std::string InputFeed::promptLabel(std::string_view action) const {
  if (texts_ == nullptr) {
    return {};
  }
  return ui::promptLabel(actionMap(), device_, family_, action, *texts_);
}

PromptGlyph InputFeed::promptGlyph(std::string_view action) const {
  if (texts_ == nullptr) {
    return {};
  }
  return ui::promptGlyph(actionMap(), device_, family_, action, *texts_);
}

const input::ActionMap& InputFeed::actionMap() const {
  static const input::ActionMap defaults = input::defaultActionMap();
  return state_ != nullptr ? state_->actionMap() : defaults;
}

} // namespace dwe::ui
