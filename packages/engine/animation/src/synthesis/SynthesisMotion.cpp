#include "synthesis/SynthesisMotion.hpp"

#include <algorithm>
#include <cmath>
#include <numbers>

#include "synthesis/SynthesisMath.hpp"

namespace dwe::animation::synthesis {

using assets::MotionKind;
using assets::MotionRecipe;

namespace {

constexpr float TwoPi = 2.0F * std::numbers::pi_v<float>;

// The parts of the shapes the motions share: how long the wind-ups and the recoveries take, as
// parts of the clip.
constexpr float LieDownPart = 0.3F;
constexpr float SquatPart = 0.25F;
constexpr float GuardPart = 0.3F;
constexpr float RecoilPeakPart = 0.15F;
constexpr float RecoilRecoverPart = 0.6F;
constexpr float FallPart = 0.6F;
constexpr float RisePart = 0.7F;
constexpr float LungeWindUpPart = 0.6F;
constexpr float LungeWindUpBack = 0.4F;
constexpr float LungeHoldPart = 0.15F;
// The arms follow the legs' swing at this part, the other way; the body rolls at this part of it.
constexpr float StrideArmPart = 0.6F;
constexpr float StrideRollPart = 0.1F;
// The breath of a lying body, in hips' heights, and how much faster a squatting one shivers.
constexpr float LieBreath = 0.01F;
constexpr float SquatShiverRate = 6.0F;
constexpr float SquatShiverDegrees = 2.0F;
// A lunge's punch swings the arms this much more than the body bends.
constexpr float LungeArmPart = 1.5F;
// How far an upright body moves for its lean: its top's shift, in parts of the hips' height.
constexpr float UprightShiftPart = 1.0F;

// A motion at one moment: what the kinds draw their shapes from.
struct Moment {
  const MotionRecipe& motion;
  float u;
  float hipsHeight;
  float beats;
  // The motion's sine over its beats, and its lift in model units.
  float wave;
  float lift;
};

// What a kind adds: the pose, and the body's turn about each axis, in degrees.
struct Motion {
  MotionPose pose;
  float pitch = 0.0F;
  float roll = 0.0F;
  float yaw = 0.0F;
};

// The lunge's bend at `u`: back on the wind-up, fully forward on the strike, held a moment and
// back.
float lungeBend(float u, float strike) {
  const float windUp = LungeWindUpPart * strike;
  if (u < windUp) {
    return -LungeWindUpBack * smooth(u / windUp);
  }
  if (u < strike) {
    return -LungeWindUpBack + ((1.0F + LungeWindUpBack) * smooth((u - windUp) / (strike - windUp)));
  }
  if (u < strike + LungeHoldPart) {
    return 1.0F;
  }
  const float left = 1.0F - strike - LungeHoldPart;
  return left > 0.0F ? 1.0F - smooth((u - strike - LungeHoldPart) / left) : 1.0F;
}

void breathe(const Moment& m, Motion& out) {
  out.pose.bodyOffset.y = m.lift * m.wave;
  out.pose.headPitch = m.motion.angle * m.wave;
}

void stride(const Moment& m, Motion& out) {
  const float angle = m.motion.angle;
  out.pose.bodyOffset.y = m.lift * (0.5F - (0.5F * std::cos(2.0F * TwoPi * m.beats * m.u)));
  out.pose.leftLeg = angle * m.wave;
  out.pose.rightLeg = -angle * m.wave;
  out.pose.leftArm = -StrideArmPart * angle * m.wave;
  out.pose.rightArm = StrideArmPart * angle * m.wave;
  out.roll = StrideRollPart * angle * m.wave;
}

void bounce(const Moment& m, Motion& out) {
  const float hop = std::max(0.0F, m.wave);
  out.pose.bodyOffset.y = m.lift * hop;
  out.pose.armsRaise = m.motion.angle * (0.5F + (0.5F * hop));
}

void shake(const Moment& m, Motion& out) {
  out.yaw = m.motion.angle * m.wave;
  out.pose.headPitch = m.motion.lean;
}

void nod(const Moment& m, Motion& out) {
  const float bend = 0.5F - (0.5F * std::cos(TwoPi * m.beats * m.u));
  out.pitch += m.motion.angle * bend;
  out.pose.headPitch = 0.5F * m.motion.angle * bend;
  out.pose.bodyOffset.y = -m.lift * bend;
}

void lie(const Moment& m, Motion& out) {
  const float down = smooth(m.u / LieDownPart);
  out.pose.bodyOffset.y = (-m.lift * down) + (LieBreath * m.hipsHeight * m.wave * down);
  out.roll = m.motion.angle * down;
  out.pitch *= down;
}

void squat(const Moment& m, Motion& out) {
  const float down = smooth(m.u / SquatPart) * smooth((1.0F - m.u) / SquatPart);
  out.pose.bodyOffset.y = -m.lift * down;
  out.pose.leftLeg = m.motion.angle * down;
  out.pose.rightLeg = m.motion.angle * down;
  out.roll = SquatShiverDegrees * std::sin(TwoPi * m.beats * SquatShiverRate * m.u) * down;
}

void droop(const Moment& m, Motion& out) {
  out.roll = m.motion.angle * m.wave;
  out.pose.headPitch = 0.5F * m.motion.lean;
}

void guard(const Moment& m, Motion& out) {
  const float in = smooth(m.u / GuardPart);
  out.pose.bodyOffset.y = -m.lift * in;
  out.pitch *= in;
  out.pose.leftArm = m.motion.angle * in;
  out.pose.rightArm = m.motion.angle * in;
}

void recoil(const Moment& m, Motion& out) {
  const float hit = m.u < RecoilPeakPart
                        ? smooth(m.u / RecoilPeakPart)
                        : 1.0F - smooth((m.u - RecoilPeakPart) / RecoilRecoverPart);
  out.pitch += (m.motion.fromBehind ? m.motion.angle : -m.motion.angle) * hit;
  out.pose.bodyOffset.y = -m.lift * hit;
}

void fallOrRise(const Moment& m, Motion& out) {
  const float down =
      m.motion.kind == MotionKind::Fall ? smooth(m.u / FallPart) : 1.0F - smooth(m.u / RisePart);
  out.roll = m.motion.angle * down;
  out.pose.bodyOffset.y = -m.lift * down;
  out.pitch *= down;
}

void lunge(const Moment& m, Motion& out) {
  const float bend = lungeBend(m.u, m.motion.strike);
  out.pitch += m.motion.angle * bend;
  out.pose.bodyOffset.z = m.lift * std::max(bend, 0.0F);
  out.pose.leftArm = LungeArmPart * m.motion.angle * std::max(bend, 0.0F);
  out.pose.rightArm = out.pose.leftArm;
}

void shapeOf(const Moment& m, Motion& out) {
  switch (m.motion.kind) {
  case MotionKind::Breathe:
    breathe(m, out);
    break;
  case MotionKind::Stride:
    stride(m, out);
    break;
  case MotionKind::Bounce:
    bounce(m, out);
    break;
  case MotionKind::Shake:
    shake(m, out);
    break;
  case MotionKind::Nod:
    nod(m, out);
    break;
  case MotionKind::Lie:
    lie(m, out);
    break;
  case MotionKind::Squat:
    squat(m, out);
    break;
  case MotionKind::Droop:
    droop(m, out);
    break;
  case MotionKind::Guard:
    guard(m, out);
    break;
  case MotionKind::Recoil:
    recoil(m, out);
    break;
  case MotionKind::Fall:
  case MotionKind::Rise:
    fallOrRise(m, out);
    break;
  case MotionKind::Lunge:
    lunge(m, out);
    break;
  }
}

} // namespace

MotionPose motionAt(const MotionRecipe& motion, float u, float hipsHeight, bool upright) {
  const auto beats = static_cast<float>(motion.beats);
  const Moment moment{.motion = motion,
                      .u = u,
                      .hipsHeight = hipsHeight,
                      .beats = beats,
                      .wave = std::sin(TwoPi * beats * u),
                      .lift = motion.height * hipsHeight};
  Motion out;
  out.pitch = motion.lean;
  shapeOf(moment, out);
  if (upright) {
    // The lean's top moves the body instead: forward (+z) on a forward lean.
    out.pose.bodyOffset.z += UprightShiftPart * hipsHeight * std::sin(glm::radians(out.pitch));
    out.pitch = 0.0F;
  }
  out.pose.bodyTurn = about(AxisY, out.yaw) * about(AxisX, out.pitch) * about(AxisZ, out.roll);
  return out.pose;
}

} // namespace dwe::animation::synthesis
