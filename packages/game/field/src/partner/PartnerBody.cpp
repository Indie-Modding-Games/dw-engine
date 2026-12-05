#include <CoreOriginalMath.hpp>
#include <PartnerBody.hpp>

#include "partner/PartnerUnits.hpp"

namespace dwe::game::field {

namespace {

using assets::RootStep;

// anim.c: the location carries 15 bits of fraction (locX = location << 15).
constexpr std::int32_t FractionBits = 15;
// ApplyMatrixLV on a step << 15 by a matrix of 4096 for 1: the step times the matrix entry, << 3.
constexpr std::int32_t MatrixToFraction = 3;

std::int64_t locationOf(std::int32_t whole) {
  return static_cast<std::int64_t>(whole) << FractionBits;
}

std::int32_t wholeOf(std::int64_t location) {
  return static_cast<std::int32_t>(location >> FractionBits);
}

// A step of the clip along the rotation, in 1/32768ths (calculatePosMatrix's RotMatrix of the
// root's rotation, applied to the momentum: the model faces its -z in the original's axes).
OriginalPoint turnedStep(RootStep step, std::int32_t rotation) {
  const std::int64_t sine = core::original::rsin(rotation);
  const std::int64_t cosine = core::original::rcos(rotation);
  const std::int64_t side = step.side;
  const std::int64_t back = -static_cast<std::int64_t>(step.forward);
  return {.x = static_cast<std::int32_t>(((cosine * side) + (sine * back)) << MatrixToFraction),
          .z = static_cast<std::int32_t>(((-sine * side) + (cosine * back)) << MatrixToFraction)};
}

void advance(PartnerPlaying& playing, const assets::ClipMotion& motion) {
  // The extracted clip ends a forever loop on its last frame (formats: animation.cpp), so a pass
  // ends there.
  using Loops = PartnerPlaying::Loops;
  const std::size_t last = motion.length() - 1;
  if (playing.frame == 0 && motion.repeatFrom) {
    playing.loops = Loops::Forever;
  }
  std::size_t next = playing.frame + 1;
  if (playing.frame >= last) {
    if (playing.loops == Loops::Forever && motion.repeatFrom) {
      next = *motion.repeatFrom;
    } else {
      // The last pass ended (loopCount 0) or the clip has no loop: animFrame reaches frameCount.
      playing.loops = Loops::None;
      playing.running = false;
      playing.frame = next;
      return;
    }
  }
  playing.frame = next;
  playing.momentum = motion.stepAt(next).value_or(RootStep{});
}

} // namespace

void PartnerBody::place(OriginalPoint at, std::int32_t rotation) {
  position_ = at;
  rotation_ = rotation & OriginalAngleMask;
  locX_ = locationOf(at.x);
  locZ_ = locationOf(at.z);
  start(PartnerIdleClip);
}

void PartnerBody::start(std::int32_t id) {
  const std::uint32_t starts = playing_.starts + 1;
  playing_ = PartnerPlaying{};
  playing_.id = id;
  playing_.starts = starts;
  locX_ = locationOf(position_.x);
  locZ_ = locationOf(position_.z);
}

void PartnerBody::playFrom(std::int32_t clip, std::size_t frame, OriginalPoint fraction) {
  start(clip);
  locX_ = locationOf(position_.x) + fraction.x;
  locZ_ = locationOf(position_.z) + fraction.z;
  for (std::size_t i = 0; i < frame && playing_.running; ++i) {
    // Runs the clip's instructions up to that frame without moving.
    playing_.held = HeldStep;
    tick();
  }
  playing_.held = 0;
}

const assets::ClipMotion* PartnerBody::motionOf(std::int32_t id) const {
  const auto found = clips_.find(id);
  return found == clips_.end() ? nullptr : &found->second;
}

std::size_t PartnerBody::clipLength(std::int32_t id) const {
  const assets::ClipMotion* motion = motionOf(id);
  return motion == nullptr ? 1 : motion->length();
}

OriginalPoint PartnerBody::ahead() const {
  const OriginalPoint turned =
      turnedStep({.side = 0, .forward = playing_.momentum.forward}, rotation_);
  return {.x = wholeOf(locX_ + turned.x), .z = wholeOf(locZ_ + turned.z)};
}

void PartnerBody::tick() {
  // An ended clip neither moves nor goes on.
  if (!playing_.running) {
    return;
  }
  if ((playing_.held & HeldStep) == 0) {
    step();
  }
  // The clip's instructions for this frame: the next step, and its loop.
  const assets::ClipMotion* motion = motionOf(playing_.id);
  if (motion == nullptr || motion->steps.empty()) {
    playing_.running = false;
    return;
  }
  advance(playing_, *motion);
}

void PartnerBody::step() {
  // applyRootMomentum, with the sides collisionGrace found blocked cancelled.
  OriginalPoint step = turnedStep(playing_.momentum, rotation_);
  const std::uint8_t held = playing_.held;
  if (((held & NoStepTowardMinusZ) != 0 && step.z < 0) ||
      ((held & NoStepTowardPlusZ) != 0 && step.z > 0)) {
    step.z = 0;
  }
  if (((held & NoStepTowardMinusX) != 0 && step.x < 0) ||
      ((held & NoStepTowardPlusX) != 0 && step.x > 0)) {
    step.x = 0;
  }
  locX_ += step.x;
  locZ_ += step.z;
  position_ = {.x = wholeOf(locX_), .z = wholeOf(locZ_)};
}

} // namespace dwe::game::field
