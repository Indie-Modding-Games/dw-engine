#include "AnimationMomentum.hpp"

#include <cmath>
#include <cstdlib>
#include <numbers>

namespace dwe::formats::model::animation {

namespace {

// Root motion is ignored on X for these two animation ids (anim.c: applyRootMomentum).
constexpr std::uint8_t NoRootXAnimationA = 0x23;
constexpr std::uint8_t NoRootXAnimationB = 0x24;

void applyStep(BonePose& pose, std::size_t channel, std::int32_t step) {
  if (channel < FirstRotationChannel) {
    pose.scale[channel] += step;
  } else if (channel < FirstLocationChannel) {
    // The rotation is an int16 in the original and wraps.
    std::int16_t& angle = pose.rotation[channel - FirstRotationChannel];
    angle = static_cast<std::int16_t>(angle + step);
  } else {
    pose.location[channel - FirstLocationChannel] += step;
  }
}

} // namespace

std::int32_t Channel::step() {
  std::int32_t value = delta;
  if (remainder != 0) {
    counter = static_cast<std::int16_t>(counter - remainder);
    if (counter <= 0) {
      counter = static_cast<std::int16_t>(counter + reload);
      value += sign;
    }
  }
  return value;
}

void Channel::set(std::int16_t value, std::int16_t divisor) {
  delta = static_cast<std::int16_t>(value / divisor);
  remainder = static_cast<std::int16_t>(value % divisor);
  if (remainder != 0) {
    sign = remainder > 0 ? std::int8_t{1} : std::int8_t{-1};
    remainder = static_cast<std::int16_t>(std::abs(remainder));
    counter = divisor;
    reload = divisor;
  }
}

BoneMotion::BoneMotion(std::size_t boneCount, std::uint8_t animationId)
    : momentum_(boneCount), poses_(boneCount), animationId_(animationId) {}

void BoneMotion::applyMomentum() {
  for (std::size_t bone = 0; bone < poses_.size(); ++bone) {
    // The root's location channels are root motion.
    const std::size_t channels = bone == 0 ? FirstLocationChannel : ChannelCount;
    for (std::size_t channel = 0; channel < channels; ++channel) {
      Channel& state = momentum_[bone][channel];
      if (state.isMoving()) {
        applyStep(poses_[bone], channel, state.step());
      }
    }
  }
  applyRootMotion();
}

// applyRootMomentum: the root's location steps, turned by the root's rotation and scale, move the
// entity. The original does this in 4.12 fixed point on the GTE; here it is in doubles, so the
// result can differ in the last fraction of a unit.
void BoneMotion::applyRootMotion() {
  std::array<double, 3> step{};
  const bool skipsX = animationId_ == NoRootXAnimationA || animationId_ == NoRootXAnimationB;
  for (std::size_t axis = skipsX ? 1 : 0; axis < 3; ++axis) {
    step[axis] = momentum_[0][FirstLocationChannel + axis].step();
  }
  const BonePose& root = poses_[0];
  for (std::size_t axis = 0; axis < 3; ++axis) {
    step[axis] *= static_cast<double>(root.scale[axis]) / Fixed12;
  }
  const auto angle = [&](std::size_t axis) {
    return static_cast<double>(root.rotation[axis]) * 2.0 * std::numbers::pi / Fixed12;
  };
  // Rx·Ry·Rz applied to the vector: Z first, then Y, then X.
  const double cz = std::cos(angle(2));
  const double sz = std::sin(angle(2));
  const double cy = std::cos(angle(1));
  const double sy = std::sin(angle(1));
  const double cx = std::cos(angle(0));
  const double sx = std::sin(angle(0));
  const double x1 = (cz * step[0]) - (sz * step[1]);
  const double y1 = (sz * step[0]) + (cz * step[1]);
  const double z1 = step[2];
  const double x2 = (cy * x1) + (sy * z1);
  const double z2 = (-sy * x1) + (cy * z1);
  rootMotion_[0] += x2;
  rootMotion_[1] += (cx * y1) - (sx * z2);
  rootMotion_[2] += (sx * y1) + (cx * z2);
}

} // namespace dwe::formats::model::animation
