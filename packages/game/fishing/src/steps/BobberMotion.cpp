#include "steps/BobberMotion.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <utility>

#include "fishing_math.hpp"
#include "steps/FishPopulation.hpp"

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

FishPopulation BobberMotion::water() {
  return {scene_, frame_};
}

bool BobberMotion::moveBaitToHand(float maxStep) {
  const glm::vec3 target = frame_.input.baitHold;
  const glm::vec3 offset = target - tackle_.baitPosition;
  const float distance = glm::length(offset);
  if (maxStep > 0.0F && maxStep < distance) {
    tackle_.baitPosition += offset / distance * maxStep;
    return true;
  }
  tackle_.baitPosition = target;
  return false;
}

void BobberMotion::command(std::int32_t command) {
  frame_.emit(FishingEventKind::Bobber, command);
  switch (command) {
  case ToHandCommand:
    tackle_.bobber.position = frame_.input.bobberRest;
    tackle_.animation.command(BobberAnimation::Command::ToHand);
    break;
  case SinkCommand:
    water().spawnRipple(SinkRipple, tackle_.bobber.position, SinkScare, 0, FixedOne);
    tackle_.animation.command(BobberAnimation::Command::Sink);
    break;
  case NibbleCommand:
    frame_.sound(frame_.setup.rules.sounds.nibble);
    water().spawnRipple(NibbleRipple, tackle_.bobber.position, 0.0F, 0, FixedOne);
    tackle_.animation.command(BobberAnimation::Command::Nibble);
    break;
  case BiteCommand:
  case BigNibbleCommand:
    // The original sends both to the bite's dip (its big nibble's own state is never entered).
    frame_.sound(frame_.setup.rules.sounds.bite);
    water().spawnRipple(BiteRipple, tackle_.bobber.position, 0.0F, 0, FixedOne);
    tackle_.animation.command(BobberAnimation::Command::Bite);
    break;
  case LostCommand:
    tackle_.animation.command(BobberAnimation::Command::Lost);
    break;
  default:
    break;
  }
}

void BobberMotion::tickAnimation() {
  bool bobs = false;
  if (tackle_.animation.floating()) {
    // The bobber drifts a unit now and then, and rings the water once in a while.
    if (frame_.roll(1, 2) == 1) {
      tackle_.bobber.position.x += static_cast<float>(frame_.roll(-1, 1));
      tackle_.bobber.position.z += static_cast<float>(frame_.roll(-1, 1));
    }
    bobs = frame_.roll(1, BobEvery) == 1;
    if (bobs) {
      water().spawnRipple(BobRipple, tackle_.bobber.position, 0.0F, 0, FixedOne);
    }
  }
  tackle_.animation.tick(bobs);
}

void BobberMotion::tickBait(glm::vec3 previous) {
  if (!tackle_.baitShown) {
    return;
  }
  const glm::vec3 alongLine = tackle_.bobber.position - tackle_.lineStart;
  const float length = glm::length(alongLine);
  tackle_.baitPosition = tackle_.bobber.position +
                         (length > 0.0F ? alongLine / length * BaitBelowBobber : glm::vec3{0.0F});
  // The bait dips into the water while the bobber flies: a ripple that scares the fish.
  if (previous.y <= 0.0F || tackle_.baitPosition.y > 0.0F || scene_.rod.state != RodState::Flying) {
    return;
  }
  if (frame_.onWater({tackle_.baitPosition.x, 0.0F, tackle_.baitPosition.z})) {
    water().spawnRipple(0, tackle_.baitPosition, BaitScare, 0,
                        frame_.setup.place.splash * BaitSplashScale);
  }
}

void BobberMotion::tick() {
  tickAnimation();
  BobberBody& b = tackle_.bobber;
  if (b.mode == 1) {
    b.position = frame_.input.bobberRest;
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
    const glm::vec3 fromTip = b.position - tackle_.lineStart;
    const float length = glm::length(fromTip);
    if (b.lineLength > 0.0F && length > b.lineLength) {
      b.position = tackle_.lineStart + (fromTip / length * b.lineLength);
      return true;
    }
    return false;
  };
  if (keepOnLine()) {
    b.velocity += b.position - old;
  }
  b.position += b.velocity;
  keepOnLine();
  if (!frame_.visibleScreen({b.position.x, 0.0F, b.position.z})) {
    b.position.x = old.x;
    b.position.z = old.z;
    b.velocity.x = 0.0F;
    b.velocity.z = 0.0F;
  }
  tickBait(tackle_.baitPosition);
}

} // namespace dwe::game::fishing
