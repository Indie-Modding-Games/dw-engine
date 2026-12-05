#pragma once

#include <ModelAnimation.hpp>

#include <array>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace dwe::formats::model::animation {

inline constexpr std::int32_t Fixed12 = 4096;
inline constexpr std::size_t ChannelCount = 9; // scale x/y/z, rotation x/y/z, location x/y/z
inline constexpr std::size_t FirstRotationChannel = 3;
inline constexpr std::size_t FirstLocationChannel = 6;

// One channel of `MomentumData`: a velocity per tick plus a remainder spread over `reload` ticks by
// a counter.
struct Channel {
  std::int16_t reload = 0;    // scale1
  std::int16_t remainder = 0; // subDelta, |value % divisor|
  std::int16_t delta = 0;     // value / divisor
  std::int16_t counter = 0;   // subScale
  std::int8_t sign = 0;       // subValue

  [[nodiscard]] bool isMoving() const { return delta != 0 || remainder != 0; }

  // animApplyMomentum: the step for this tick, with the remainder's extra unit when the counter
  // runs out.
  std::int32_t step();

  // animReadMomentumInstruction. The C division and remainder truncate towards zero, like C++'s.
  void set(std::int16_t value, std::int16_t divisor);
};

using Momentum = std::array<Channel, ChannelCount>;

// The pose of every bone and the momentum that moves it each tick, with the root motion.
class BoneMotion {
public:
  BoneMotion(std::size_t boneCount, std::uint8_t animationId);

  [[nodiscard]] std::size_t boneCount() const { return poses_.size(); }
  [[nodiscard]] const std::vector<BonePose>& poses() const { return poses_; }
  [[nodiscard]] const std::array<double, 3>& rootMotion() const { return rootMotion_; }
  BonePose& pose(std::size_t bone) { return poses_[bone]; }
  Channel& channel(std::size_t bone, std::size_t channel) { return momentum_[bone][channel]; }

  // tickMomentum: every moving channel takes its step. The root's location channels are root
  // motion instead.
  void applyMomentum();

private:
  void applyRootMotion();

  std::vector<Momentum> momentum_;
  std::vector<BonePose> poses_;
  std::array<double, 3> rootMotion_{};
  std::uint8_t animationId_ = 0;
};

} // namespace dwe::formats::model::animation
