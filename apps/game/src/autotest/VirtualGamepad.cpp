#include "autotest/VirtualGamepad.hpp"

#include <CoreLog.hpp>

#include <algorithm>

namespace dwe::app {

VirtualGamepad::~VirtualGamepad() {
  if (platform_ != nullptr && id_) {
    platform_->detachVirtualGamepad(*id_);
  }
}

core::Result<bool> VirtualGamepad::ensure(platform::Platform& platform,
                                          const input::InputState& input) {
  if (!id_) {
    auto attached = platform.attachVirtualGamepad(family_);
    if (!attached) {
      return std::unexpected{attached.error()};
    }
    id_ = *attached;
    core::logInfo("autotest: virtual gamepad {} attached", *id_);
  }
  return std::ranges::any_of(input.devices().gamepads(),
                             [this](const input::ConnectedGamepad& pad) { return pad.id == *id_; });
}

void VirtualGamepad::setButton(platform::GamepadButton button, bool down) const {
  if (platform_ != nullptr && id_) {
    platform_->setVirtualGamepadButton(*id_, button, down);
  }
}

void VirtualGamepad::setAxis(platform::GamepadAxis axis, float value) const {
  if (platform_ != nullptr && id_) {
    platform_->setVirtualGamepadAxis(*id_, axis, value);
  }
}

} // namespace dwe::app
