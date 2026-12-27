#include <InputActionIds.hpp>
#include <UiInputFeed.hpp>
#include <UiPrompts.hpp>

#include <algorithm>
#include <array>

namespace dwe::ui {

namespace {

namespace actions = input::actions;

struct DirectionSources {
  std::string_view navigation;
  std::string_view movement;
  std::string_view cross;
};

constexpr std::array MenuSources{
    DirectionSources{actions::NavUp, actions::MoveUp, actions::CrossUp},
    DirectionSources{actions::NavDown, actions::MoveDown, actions::CrossDown},
    DirectionSources{actions::NavLeft, actions::MoveLeft, actions::CrossLeft},
    DirectionSources{actions::NavRight, actions::MoveRight, actions::CrossRight},
};

template <class Reads>
bool any(std::string_view action, MenuDirections directions, const Reads& reads) {
  if (reads(action)) {
    return true;
  }
  const auto found = std::ranges::find(MenuSources, action, &DirectionSources::navigation);
  return found != MenuSources.end() && ((directions.movementKeys && reads(found->movement)) ||
                                        (directions.cross && reads(found->cross)));
}

} // namespace

void InputFeed::bind(const input::InputState& state) {
  state_ = &state;
  device_ = state.devices().lastDevice();
  family_ = state.devices().lastGamepadFamily();
}

bool InputFeed::isDown(std::string_view action) const {
  return state_ != nullptr && any(action, directions_, [this](std::string_view source) {
           return state_->isDown(source);
         });
}

bool InputFeed::wasPressed(std::string_view action) const {
  return state_ != nullptr && any(action, directions_, [this](std::string_view source) {
           return state_->wasPressed(source);
         });
}

DeviceInUse InputFeed::deviceInUse() const {
  return {.device =
              device_ == input::DeviceKind::Gamepad ? UiDevice::Gamepad : UiDevice::KeyboardMouse,
          .family = gamepadFamilyName(family_),
          .controls = state_ != nullptr ? state_->controls().revision() : 0};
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
  if (state_ == nullptr) {
    return defaults;
  }
  const bool touch =
      device_ == input::DeviceKind::Gamepad && family_ == platform::GamepadFamily::Touch;
  return touch ? state_->controls().touch() : state_->controls().player();
}

} // namespace dwe::ui
