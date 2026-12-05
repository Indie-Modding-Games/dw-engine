#include <CoreLog.hpp>
#include <Fishing.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <utility>

#include "fishing_math.hpp"

// The bobber, its line and the bait on it (fish.c).
namespace dwe::game::fishing {

namespace {

// FISH_bobberCommand: floating, the bobber bobs (ripple -2) one frame in 60.
constexpr std::int32_t BobEvery = 60;
constexpr std::int32_t BobRipple = -2;
// The ripples of those commands (FISH_spawnRipple's kinds) and the one that scares the fish.
constexpr std::int32_t SinkRipple = -1;
constexpr std::int32_t NibbleRipple = -3;
constexpr std::int32_t BiteRipple = -4;
constexpr float SinkScare = 100.0F;
constexpr float BaitScare = 100.0F;
constexpr std::int32_t BaitSplashScale = 75;
// FISH_tickBobberPhysics: the drag is 300/4096 of the speed a frame.
constexpr float Drag = 300.0F / static_cast<float>(FixedOne);
// FISH_tickBaitSprite: the bait hangs this far below the bobber along the line.
constexpr float BaitBelowBobber = 100.0F;

} // namespace

bool Fishing::moveBaitToHand(float maxStep) {
  const glm::vec3 target = input_->baitHold;
  const glm::vec3 offset = target - baitPosition_;
  const float distance = glm::length(offset);
  if (maxStep > 0.0F && maxStep < distance) {
    baitPosition_ += offset / distance * maxStep;
    return true;
  }
  baitPosition_ = target;
  return false;
}

void Fishing::bobberCommand(std::int32_t command) {
  emit(FishingEventKind::Bobber, command);
  switch (command) {
  case ToHandCommand:
    bobber_.position = input_->bobberRest;
    bobberAnimation_.command(BobberAnimation::Command::ToHand);
    break;
  case SinkCommand:
    spawnRipple(SinkRipple, bobber_.position, SinkScare, 0, FixedOne);
    bobberAnimation_.command(BobberAnimation::Command::Sink);
    break;
  case NibbleCommand:
    sound(rules_.sounds.nibble);
    spawnRipple(NibbleRipple, bobber_.position, 0.0F, 0, FixedOne);
    bobberAnimation_.command(BobberAnimation::Command::Nibble);
    break;
  case BiteCommand:
  case BigNibbleCommand:
    // The original sends both to the bite's dip (its big nibble's own state is never entered).
    sound(rules_.sounds.bite);
    spawnRipple(BiteRipple, bobber_.position, 0.0F, 0, FixedOne);
    bobberAnimation_.command(BobberAnimation::Command::Bite);
    break;
  case LostCommand:
    bobberAnimation_.command(BobberAnimation::Command::Lost);
    break;
  default:
    break;
  }
}

void Fishing::tickBobberAnimation() {
  bool bobs = false;
  if (bobberAnimation_.floating()) {
    // The bobber drifts a unit now and then, and rings the water once in a while.
    if (roll(1, 2) == 1) {
      bobber_.position.x += static_cast<float>(roll(-1, 1));
      bobber_.position.z += static_cast<float>(roll(-1, 1));
    }
    bobs = roll(1, BobEvery) == 1;
    if (bobs) {
      spawnRipple(BobRipple, bobber_.position, 0.0F, 0, FixedOne);
    }
  }
  bobberAnimation_.tick(bobs);
}

void Fishing::tickBait(glm::vec3 previous) {
  if (!baitShown_) {
    return;
  }
  const glm::vec3 alongLine = bobber_.position - lineStart_;
  const float length = glm::length(alongLine);
  baitPosition_ =
      bobber_.position + (length > 0.0F ? alongLine / length * BaitBelowBobber : glm::vec3{0.0F});
  // The bait dips into the water while the bobber flies: a ripple that scares the fish.
  if (previous.y <= 0.0F || baitPosition_.y > 0.0F || state_ != RodState::Flying) {
    return;
  }
  if (onWater({baitPosition_.x, 0.0F, baitPosition_.z})) {
    spawnRipple(0, baitPosition_, BaitScare, 0, place_.splash * BaitSplashScale);
  }
}

void Fishing::tickBobber() {
  tickBobberAnimation();
  Bobber& b = bobber_;
  if (b.mode == 1) {
    b.position = input_->bobberRest;
    return;
  }
  if (b.mode < 2) {
    return;
  }
  const glm::vec3 old = b.position;
  for (int axis = 0; axis < 3; ++axis) {
    float& v = b.velocity[axis];
    const float slow = std::trunc(v * Drag);
    // At rest the drag still takes one unit toward zero.
    float step = slow;
    if (step == 0.0F && v != 0.0F) {
      step = v > 0.0F ? 1.0F : -1.0F;
    }
    v -= step;
  }
  b.velocity.y -= b.gravity;
  const auto keepOnLine = [&] {
    const glm::vec3 fromTip = b.position - lineStart_;
    const float length = glm::length(fromTip);
    if (b.lineLength > 0.0F && length > b.lineLength) {
      b.position = lineStart_ + (fromTip / length * b.lineLength);
      return true;
    }
    return false;
  };
  if (keepOnLine()) {
    b.velocity += b.position - old;
  }
  b.position += b.velocity;
  keepOnLine();
  if (!visibleScreen({b.position.x, 0.0F, b.position.z})) {
    b.position.x = old.x;
    b.position.z = old.z;
    b.velocity.x = 0.0F;
    b.velocity.z = 0.0F;
  }
  tickBait(baitPosition_);
}

} // namespace dwe::game::fishing
