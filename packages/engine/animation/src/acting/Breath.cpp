#include "acting/Breath.hpp"

#include <utility>

namespace dwe::animation::acting {

namespace {

constexpr double WakeSeconds = 0.8;
constexpr double LidSeconds = 0.05;
constexpr double ClosedSeconds = 0.08;

Pose meanOf(const SoftClip& clip) {
  Pose mean = clip.poses.front();
  for (std::size_t i = 1; i < clip.poses.size(); ++i) {
    mixPose(mean, clip.poses[i], 1.0F / static_cast<float>(i + 1));
  }
  return mean;
}

} // namespace

Breath::Breath(const SoftClip* idle, float speed, Pose rest)
    : idle_(idle), speed_(speed), rest_(std::move(rest)),
      mean_(idle != nullptr ? meanOf(*idle) : rest_), phase_(RestSecond) {}

void Breath::breathe(Pose& pose, double seconds, std::mt19937& random) {
  pose = rest_;
  if (idle_ == nullptr) {
    return;
  }
  lived_ += seconds;
  phase_ += seconds * static_cast<double>(speed_ * (1.0F + (0.22F * pace_.next(seconds, random))));
  Pose breath = rest_;
  idle_->sample(phase_, breath);
  Pose sized = mean_;
  mixPose(sized, breath, 1.05F + (0.35F * size_.next(seconds, random)));
  mixPose(pose, sized, ease(lived_ / WakeSeconds));
}

Eyelids Breath::blink(double now, std::mt19937& random) {
  const double since = now - nextBlink_;
  if (since < 0.0) {
    return Eyelids::Open;
  }
  if (since < LidSeconds) {
    return Eyelids::Half;
  }
  if (since < LidSeconds + ClosedSeconds) {
    return Eyelids::Closed;
  }
  if (since < (2.0 * LidSeconds) + ClosedSeconds) {
    return Eyelids::Half;
  }
  const bool twice = std::uniform_real_distribution<>{0.0, 1.0}(random) < 0.15;
  nextBlink_ = now + (twice ? 0.12 : std::uniform_real_distribution<>{1.6, 4.0}(random));
  return Eyelids::Open;
}

} // namespace dwe::animation::acting
