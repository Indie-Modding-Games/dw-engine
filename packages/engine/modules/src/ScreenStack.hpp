#pragma once

#include <FeatureScreen.hpp>
#include <dwe/input/input_state.hpp>

#include <vector>

namespace dwe::modules {

// The screens open now, the last opened on top: one list instead of a flag per screen. Only the top
// one gets the input.
class ScreenStack {
public:
  // Puts the screen on top; one already open moves to the top.
  void push(FeatureScreen& screen);
  // Takes the screen out wherever it is.
  void remove(const FeatureScreen& screen);

  [[nodiscard]] FeatureScreen* top() const;
  [[nodiscard]] bool empty() const { return screens_.empty(); }
  [[nodiscard]] bool contains(const FeatureScreen& screen) const;

  // Gives the input to the top screen, if any.
  void press(const input::InputState& input) const;

private:
  std::vector<FeatureScreen*> screens_;
};

} // namespace dwe::modules
