#pragma once

#include <AudioMixing.hpp>

#include <algorithm>
#include <array>
#include <utility>

#include "orders/OrderSender.hpp"

namespace dwe::audio {

// A volume or a send from 0 to 1: values outside are clamped, and NaN is silence.
[[nodiscard]] inline float clampedVolume(float volume) {
  return volume > 0.0F ? std::min(volume, 1.0F) : 0.0F;
}

// The volumes and the reverb switch as the game last set them, which the mixer ramps to.
class MixControls {
public:
  void setVolume(OrderSender& orders, VolumeControl control, float volume);
  void setReverb(OrderSender& orders, bool enabled);
  [[nodiscard]] float volume(VolumeControl control) const {
    return volumes_[std::to_underlying(control)];
  }
  [[nodiscard]] bool reverb() const { return reverb_; }

private:
  std::array<float, VolumeControlCount> volumes_{1.0F, 1.0F, 1.0F, 1.0F, 1.0F};
  bool reverb_ = true;
};

} // namespace dwe::audio
