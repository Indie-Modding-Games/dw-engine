#pragma once

#include <AnimationPlayer.hpp>

#include <cstdint>

#include "save_indicator.hpp"

namespace dwe::app {

// A figure walking and running along its lane (LaneRunner): the clips of the lane's two gaits, the
// one playing, and whether a turn is blending into it.
class LaneGaits {
public:
  explicit LaneGaits(float laneHalf) : runner_(laneHalf) {}

  // The partner's walk and run (PartnerFollow.hpp), one for each gait of the lane, the other in
  // place of a missing one, else its idle; the lane moves it, so the clips' root motion is left
  // out. False when `pose` has none of them.
  bool start(animation::AnimationPlayer& pose);
  // Moves the lane and the legs on by `seconds`.
  void advance(animation::AnimationPlayer& pose, float seconds);
  [[nodiscard]] const LaneRunner& runner() const { return runner_; }

private:
  [[nodiscard]] std::uint32_t clipOf(LaneRunner::Gait gait) const {
    return gait == LaneRunner::Gait::Run ? runClip_ : walkClip_;
  }

  LaneRunner runner_;
  std::uint32_t walkClip_ = 0;
  std::uint32_t runClip_ = 0;
  std::uint32_t clip_ = 0;
  bool switching_ = false;
};

} // namespace dwe::app
