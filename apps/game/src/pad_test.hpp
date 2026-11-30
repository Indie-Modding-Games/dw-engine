#pragma once

#include <dwe/platform/events.hpp>

#include <array>
#include <optional>
#include <string>
#include <string_view>

namespace dwe::app {

// What the launcher's "Test the controller" page shows: which buttons of the pad are down, where
// its sticks and triggers are, and the last button pressed. It follows the platform's gamepad
// events (the same ones the game reads), so a button that lights here is a button the game
// receives.
class PadTest {
public:
  // Takes an event; the ones that are not about the pad are ignored. Returns whether it changed
  // what the page shows.
  bool apply(const platform::Event& event);

  [[nodiscard]] bool connected() const { return connected_; }
  [[nodiscard]] const std::string& name() const { return name_; }
  [[nodiscard]] platform::GamepadFamily family() const { return family_; }
  [[nodiscard]] bool down(platform::GamepadButton button) const {
    return buttons_[static_cast<std::size_t>(button)];
  }
  [[nodiscard]] float axis(platform::GamepadAxis axis) const {
    return axes_[static_cast<std::size_t>(axis)];
  }
  [[nodiscard]] std::optional<platform::GamepadButton> last() const { return last_; }
  [[nodiscard]] int presses() const { return presses_; }

private:
  bool connected_ = false;
  std::string name_;
  platform::GamepadFamily family_ = platform::GamepadFamily::Generic;
  platform::GamepadId id_ = 0;
  std::array<bool, platform::GamepadButtonCount> buttons_{};
  std::array<float, platform::GamepadAxisCount> axes_{};
  std::optional<platform::GamepadButton> last_;
  int presses_ = 0;
};

// The label of a button as the pad's family prints it ("A", "Cross", "B"; the shoulders and sticks
// are the same everywhere: "LB", "RB", "L3", "R3", "Up"...).
[[nodiscard]] std::string_view padButtonLabel(platform::GamepadButton button,
                                              platform::GamepadFamily family);
// The name of an axis for the page ("Left stick X", "Right trigger").
[[nodiscard]] std::string_view padAxisLabel(platform::GamepadAxis axis);

} // namespace dwe::app
