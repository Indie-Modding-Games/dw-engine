#include "player/ClipClock.hpp"

#include <AnimationClipSampling.hpp>
#include <CoreLog.hpp>

#include <cmath>
#include <string>

namespace dwe::animation {

float clampClipSpeed(float speed) {
  if (std::isfinite(speed) && speed >= 0.0F && speed <= MaxClipSpeed) {
    return speed;
  }
  return std::isfinite(speed) && speed > 0.0F ? MaxClipSpeed : (std::isnan(speed) ? 1.0F : 0.0F);
}

void ClipClock::start(const assets::AnimationClip& clip, float speed) {
  clip_ = &clip;
  time_ = 0.0;
  setSpeed(speed);
}

void ClipClock::setSpeed(float speed) {
  if (!std::isfinite(speed) || speed < 0.0F || speed > MaxClipSpeed) {
    warnOnce(badSpeedWarned_, "got a play speed outside 0..8", speed);
  }
  speed_ = clampClipSpeed(speed);
}

float ClipClock::checkedStep(float seconds) {
  if (std::isfinite(seconds) && seconds >= 0.0F) {
    return seconds;
  }
  warnOnce(badStepWarned_, "got a step that is not a time", seconds);
  return 0.0F;
}

void ClipClock::advance(float seconds) {
  time_ += static_cast<double>(seconds) * static_cast<double>(speed_);
}

bool ClipClock::finished() const {
  return clip_ != nullptr && !clip_->repeat && time_ >= static_cast<double>(clip_->duration);
}

std::uint64_t ClipClock::passes() const {
  if (clip_ == nullptr) {
    return 0;
  }
  if (!clip_->repeat) {
    return finished() ? 1 : 0;
  }
  return locate(*clip_, time_).repeats;
}

bool ClipClock::playedThrough() const {
  return clip_ != nullptr && time_ >= static_cast<double>(clip_->duration);
}

void ClipClock::warnOnce(bool& warned, std::string_view what, double value) const {
  if (!warned) {
    warned = true;
    core::logWarning("animation: clip '{}' {} ({}): clamped; further ones are not logged",
                     clip_ != nullptr ? clip_->name : std::string{}, what, value);
  }
}

} // namespace dwe::animation
