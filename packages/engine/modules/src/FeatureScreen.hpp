#pragma once

#include <dwe/input/input_state.hpp>

#include <string_view>

namespace dwe::modules {

// Something the player looks at that takes the input while it is on top of the ScreenStack: a
// menu, a shop, a talk.
class FeatureScreen {
public:
  FeatureScreen() = default;
  virtual ~FeatureScreen() = default;
  FeatureScreen(const FeatureScreen&) = delete;
  FeatureScreen& operator=(const FeatureScreen&) = delete;
  FeatureScreen(FeatureScreen&&) = delete;
  FeatureScreen& operator=(FeatureScreen&&) = delete;

  // The screen's name in the log and the bug report (its document's, as a rule).
  [[nodiscard]] virtual std::string_view name() const = 0;
  virtual void press(const input::InputState& input) = 0;
};

} // namespace dwe::modules
