#pragma once

#include <InputState.hpp>
#include <LocalizationCatalog.hpp>
#include <PlatformEvents.hpp>
#include <UiHostInput.hpp>

#include <string>
#include <string_view>

namespace dwe::ui {

// The app's input behind HostInput: the state of the last tick (UiFrame::tick) with the device it
// was on then, and the prompts of its controls in the texts' language.
class InputFeed final : public HostInput {
public:
  explicit InputFeed(const localization::Catalog& texts) : texts_{&texts} {}

  void bind(const input::InputState& state);

  [[nodiscard]] bool isDown(std::string_view action) const override;
  [[nodiscard]] bool wasPressed(std::string_view action) const override;
  [[nodiscard]] DeviceInUse deviceInUse() const override;
  [[nodiscard]] std::string promptLabel(std::string_view action) const override;
  [[nodiscard]] PromptGlyph promptGlyph(std::string_view action) const override;

private:
  // The player's controls, or the default ones before the first tick.
  [[nodiscard]] const input::ActionMap& actionMap() const;

  const localization::Catalog* texts_;
  const input::InputState* state_ = nullptr;
  input::DeviceKind device_ = input::DeviceKind::KeyboardMouse;
  platform::GamepadFamily family_ = platform::GamepadFamily::Generic;
};

} // namespace dwe::ui
