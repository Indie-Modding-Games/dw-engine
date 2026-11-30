#include "touch_scroll.hpp"

#include <algorithm>
#include <cmath>

namespace dwe::app::touch {

void DragScroll::press(float pos, float scroll) {
  pressed_ = true;
  dragging_ = false;
  coasting_ = false;
  startPos_ = pos;
  startScroll_ = scroll;
  lastScroll_ = scroll;
  velocity_ = 0.0F;
}

std::optional<float> DragScroll::move(float pos, float dt) {
  if (!pressed_) {
    return std::nullopt;
  }
  if (!dragging_) {
    if (std::fabs(pos - startPos_) < tuning_.thresholdPx) {
      return std::nullopt;
    }
    dragging_ = true;
  }
  // The content follows the finger: the finger going up moves the scroll down.
  const float target = startScroll_ - (pos - startPos_);
  const float seconds = std::max(dt, 1.0F / 240.0F);
  const float instant = (target - lastScroll_) / seconds;
  velocity_ = velocity_ * 0.4F + instant * 0.6F;
  velocity_ = std::clamp(velocity_, -tuning_.maxSpeedPx, tuning_.maxSpeedPx);
  lastScroll_ = target;
  return target;
}

void DragScroll::release() {
  coasting_ = pressed_ && dragging_ && std::fabs(velocity_) >= tuning_.stopSpeedPx;
  pressed_ = false;
  dragging_ = false;
  if (!coasting_) {
    velocity_ = 0.0F;
  }
}

std::optional<float> DragScroll::coast(float scroll, float maxScroll, float dt) {
  if (!coasting_) {
    return std::nullopt;
  }
  const float limit = std::max(maxScroll, 0.0F);
  const float next = std::clamp(scroll + velocity_ * dt, 0.0F, limit);
  velocity_ *= std::exp(-tuning_.frictionPerSecond * dt);
  if (std::fabs(velocity_) < tuning_.stopSpeedPx || next <= 0.0F || next >= limit) {
    coasting_ = false;
    velocity_ = 0.0F;
  }
  return next;
}

void DragScroll::cancel() {
  pressed_ = false;
  dragging_ = false;
  coasting_ = false;
  velocity_ = 0.0F;
}

float sliderValueAt(float x, float trackLeft, float trackRight, float lo, float hi, float step) {
  if (trackRight <= trackLeft || hi <= lo) {
    return lo;
  }
  const float fraction = std::clamp((x - trackLeft) / (trackRight - trackLeft), 0.0F, 1.0F);
  float value = lo + fraction * (hi - lo);
  if (step > 0.0F) {
    value = lo + std::round((value - lo) / step) * step;
  }
  return std::clamp(value, lo, hi);
}

float sliderFraction(float value, float lo, float hi) {
  if (hi <= lo) {
    return 0.0F;
  }
  return std::clamp((value - lo) / (hi - lo), 0.0F, 1.0F);
}

} // namespace dwe::app::touch
