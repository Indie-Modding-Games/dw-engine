#include "orders/MixControls.hpp"

namespace dwe::audio {

void MixControls::setVolume(OrderSender& orders, VolumeControl control, float volume) {
  const float clamped = clampedVolume(volume);
  volumes_[std::to_underlying(control)] = clamped;
  orders.send(VolumeOrder{.control = control, .volume = clamped});
}

void MixControls::setReverb(OrderSender& orders, bool enabled) {
  reverb_ = enabled;
  orders.send(ReverbOrder{.enabled = enabled});
}

} // namespace dwe::audio
