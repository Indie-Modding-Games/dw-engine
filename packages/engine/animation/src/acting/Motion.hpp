#pragma once

#include <algorithm>
#include <cmath>
#include <numbers>
#include <random>

namespace dwe::animation::acting {

// 0 to 1 with no corner at either end.
[[nodiscard]] inline float ease(double x) {
  const double u = std::clamp(x, 0.0, 1.0);
  return static_cast<float>(u * u * u * ((u * ((6.0 * u) - 15.0)) + 10.0));
}

// Follows a wish as a head does: it starts softly, goes and settles (second order).
template <typename Value>
class Follower {
public:
  Follower(double hertz, double damping)
      : pull_(2.0 * std::numbers::pi * hertz), damping_(damping) {}

  const Value& follow(const Value& wish, double seconds) {
    const int steps = std::max(1, static_cast<int>(std::ceil(seconds * StepsPerSecond)));
    const auto h = static_cast<float>(seconds / steps);
    const auto stiffness = static_cast<float>(pull_ * pull_);
    const auto drag = static_cast<float>(2.0 * damping_ * pull_);
    for (int i = 0; i < steps; ++i) {
      speed_ += (((wish - value_) * stiffness) - (speed_ * drag)) * h;
      value_ += speed_ * h;
    }
    return value_;
  }
  [[nodiscard]] const Value& value() const { return value_; }

private:
  static constexpr double StepsPerSecond = 240.0;

  double pull_;
  double damping_;
  Value value_{};
  Value speed_{};
};

// A line that wanders between -1 and 1 and never repeats: a new wish every `slow` seconds.
class Wander {
public:
  explicit Wander(double slow) : slow_(slow) {}

  float next(double seconds, std::mt19937& random) {
    for (at_ += seconds / slow_; at_ >= 1.0; at_ -= 1.0) {
      from_ = to_;
      to_ = std::uniform_real_distribution<float>{-1.0F, 1.0F}(random);
    }
    return from_ + ((to_ - from_) * ease(at_));
  }

private:
  double slow_;
  double at_ = 1.0;
  float from_ = 0.0F;
  float to_ = 0.0F;
};

} // namespace dwe::animation::acting
