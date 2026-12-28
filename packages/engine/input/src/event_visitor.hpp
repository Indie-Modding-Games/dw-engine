#pragma once

#include <InputState.hpp>
#include <PlatformEvents.hpp>

namespace dwe::input {

// Sends each platform event to the device package that owns it, and turns what the device reports
// into actions and the device in use.
class InputEventVisitor {
public:
  explicit InputEventVisitor(InputState& state) : state_{state} {}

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
  // The controls the pad drives: the touch screen's own buttons keep the default ones.
  [[nodiscard]] const ActionMap& padMap(platform::GamepadId id) const;
  void notePressed(const ActionMap& map, const Binding& changed, bool byMouse) const;

  InputState& state_;
};

} // namespace dwe::input
