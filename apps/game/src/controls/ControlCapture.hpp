#pragma once

#include <ControlRebinding.hpp>
#include <InputBinding.hpp>
#include <InputState.hpp>
#include <PlatformEvents.hpp>

#include <array>
#include <optional>
#include <string>

namespace dwe::app {

// The wait for a new control: the first key, button, trigger or stick of its side that goes down.
class ControlCapture {
public:
  struct Step {
    // The event was the wait's and nothing else may take it.
    bool taken = false;
    bool cancelled = false;
    std::optional<input::Binding> control = std::nullopt;
  };

  static constexpr double WaitSeconds = 8.0;
  // A frame counts at most this: a computer that stops for a moment does not eat the wait.
  static constexpr double LongestFrame = 0.25;

  void start(std::string action, input::ControlSide side, const input::InputState& input);
  void stop() { action_.clear(); }

  [[nodiscard]] bool waiting() const { return !action_.empty(); }
  [[nodiscard]] const std::string& action() const { return action_; }
  [[nodiscard]] input::ControlSide side() const { return side_; }
  [[nodiscard]] int secondsLeft() const;

  // Each frame of the wait. False once it ran out.
  bool advance(double nowSeconds);
  // Escape, a click of the pointer's two buttons or the other side's buttons cancel the wait.
  [[nodiscard]] Step take(const platform::Event& event);

private:
  [[nodiscard]] Step takeAxis(const platform::GamepadAxisMoved& moved);
  [[nodiscard]] Step pressed(const input::Binding& control) const;

  std::string action_;
  input::ControlSide side_ = input::ControlSide::KeyboardMouse;
  double left_ = 0.0;
  std::optional<double> last_;
  // The axes that were let go since the wait began: a stick still held from the menu is no answer.
  std::array<bool, platform::GamepadAxisCount> rested_{};
};

} // namespace dwe::app
