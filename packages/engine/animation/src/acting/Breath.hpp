#pragma once

#include <FigureActing.hpp>

#include <random>

#include "acting/Motion.hpp"
#include "acting/SoftClips.hpp"

namespace dwe::animation::acting {

// What a figure does with nothing to do: its idle clip, slowed, whose size and pace wander, and its
// blinks.
class Breath {
public:
  // Without an idle clip it stands as `rest` has it.
  Breath(const SoftClip* idle, float speed, Pose rest);

  void breathe(Pose& pose, double seconds, std::mt19937& random);
  [[nodiscard]] Eyelids blink(double now, std::mt19937& random);

private:
  const SoftClip* idle_;
  float speed_;
  Pose rest_;
  Pose mean_;
  double phase_;
  double lived_ = 0.0;
  double nextBlink_ = 1.4;
  Wander pace_{2.3};
  Wander size_{3.1};
};

// The second of the idle clip a figure is at rest in.
inline constexpr double RestSecond = 4.0 / 24.0;

} // namespace dwe::animation::acting
