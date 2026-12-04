#pragma once

#include <dwe/core/error.hpp>
#include <dwe/input/input_state.hpp>
#include <dwe/platform/events.hpp>
#include <dwe/platform/platform.hpp>

#include <optional>

namespace dwe::app {

// The route's virtual gamepad on the platform, plugged in by the first step that needs it and
// unplugged with the driver.
class VirtualGamepad {
public:
  explicit VirtualGamepad(platform::GamepadFamily family) : family_(family) {}
  VirtualGamepad(const VirtualGamepad&) = delete;
  VirtualGamepad& operator=(const VirtualGamepad&) = delete;
  VirtualGamepad(VirtualGamepad&&) = delete;
  VirtualGamepad& operator=(VirtualGamepad&&) = delete;
  ~VirtualGamepad();

  // The platform of this frame, which the queued moves reach.
  void use(platform::Platform* platform) { platform_ = platform; }
  // Plugs it in once; true once the input sees it.
  core::Result<bool> ensure(platform::Platform& platform, const input::InputState& input);
  [[nodiscard]] bool plugged() const { return id_.has_value(); }
  void setButton(platform::GamepadButton button, bool down) const;
  void setAxis(platform::GamepadAxis axis, float value) const;

private:
  platform::GamepadFamily family_;
  platform::Platform* platform_ = nullptr;
  std::optional<platform::GamepadId> id_;
};

} // namespace dwe::app
