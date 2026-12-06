#include "controls/IdleFade.hpp"

#include <algorithm>

#include "touch_constants.hpp"

namespace dwe::input::touch {

float IdleFade::frame(std::uint64_t nowMs, bool held) {
  const float seconds =
      lastFrameMs_ == 0 ? 0.0F : static_cast<float>(nowMs - lastFrameMs_) / MillisecondsPerSecond;
  lastFrameMs_ = nowMs;
  if (touched_ || held) {
    lastTouchMs_ = nowMs;
  }
  touched_ = false;
  return seconds;
}

float IdleFade::opacity(std::uint64_t nowMs) const {
  const auto quiet = static_cast<float>(nowMs - lastTouchMs_);
  const float fade = std::clamp((quiet - static_cast<float>(IdleMs)) / FadeMs, 0.0F, 1.0F);
  return 1.0F - (fade * (1.0F - RestingOpacity));
}

} // namespace dwe::input::touch
