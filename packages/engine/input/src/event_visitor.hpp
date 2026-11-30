#pragma once

#include <dwe/input/input_state.hpp>
#include <dwe/platform/events.hpp>

namespace dwe::input {

// Sends each platform event to the device package that owns it, and turns what the device reports
// into actions and the device in use.
class InputState::EventVisitor {
public:
  explicit EventVisitor(InputState& state) : state_{state} {}

  void operator()(const platform::KeyChanged& key) const;
  void operator()(const platform::MouseButtonChanged& mouse) const;
  void operator()(const platform::MouseMoved& moved) const;
  void operator()(const platform::MouseWheelMoved& wheel) const;
  void operator()(const platform::FocusLost& lost) const;
  void operator()(const platform::GamepadConnected& connected) const;
  void operator()(const platform::GamepadDisconnected& disconnected) const;
  void operator()(const platform::GamepadButtonChanged& button) const;
  void operator()(const platform::GamepadAxisMoved& axis) const;

  template <typename OtherEvent>
  void operator()(const OtherEvent& /*unused*/) const {}

private:
  InputState& state_;
};

} // namespace dwe::input
