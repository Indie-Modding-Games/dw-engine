#include "steps/RodCasting.hpp"

#include <CoreLog.hpp>

#include <cmath>
#include <cstdint>

#include "fishing_math.hpp"

// The throw and the end of a cast (fish.c: FISH_tickRod).
namespace dwe::game::fishing {

namespace {

// The player's animations while fishing (FISH_tickRod: startAnimation).
constexpr std::int32_t StandAnimation = 0;
constexpr std::int32_t HoldRodAnimation = 0x1c;
constexpr std::int32_t ThrowAnimation = 0x1e;
// The bobber flies after the throw (FISH_tickBobberPhysics).
constexpr float FlightGravity = 3.0F;

} // namespace

BobberMotion RodCasting::bobber() {
  return {scene_, frame_};
}

void RodCasting::giveUp() {
  if (!frame_.input.hasBait) {
    rod_.to(RodState::Ending);
    return;
  }
  frame_.animate(StandAnimation);
  tackle_.bobberShown = false;
  // FISH_clearBaitSprite (FISH_hideBaitSprite).
  tackle_.baitShown = false;
  // FISH_initBobberAnim.
  tackle_.animation.reset();
  tackle_.lineShown = false;
  tackle_.bobber.mode = 0;
  rod_.to(RodState::ToPlayer);
}

void RodCasting::cast() {
  tackle_.bobber.position = frame_.input.bobberRest;
  if (rod_.baitEaten) {
    giveUp();
    return;
  }
  frame_.animate(HoldRodAnimation);
  bobber().command(ToHandCommand);
  tackle_.bobber.mode = 1;
  tackle_.lineShown = true;
  tackle_.baitShown = true;
  bobber().moveBaitToHand(0.0F);
  rod_.to(RodState::ToBobber);
}

void RodCasting::release() {
  frame_.animate(ThrowAnimation);
  const std::int32_t power = rod_.framesOnState + frame_.setup.rules.cast.powerBonus;
  tackle_.bobber.mode = 3;
  tackle_.bobber.position = tackle_.lineStart;
  tackle_.throwFromTip = true;
  tackle_.bobber.lineLength = 0.0F;
  tackle_.bobber.gravity = FlightGravity;
  const std::int32_t speed =
      remapClamped(power, {.min = 0, .max = frame_.setup.rules.cast.powerMax},
                   {.min = frame_.setup.rules.cast.minSpeed,
                    .max = rod_.rod == Rod::Amazing ? frame_.setup.rules.cast.amazingRodSpeed
                                                    : frame_.setup.rules.cast.oldRodSpeed});
  glm::vec2 facing{frame_.input.playerFacing.x, frame_.input.playerFacing.z};
  facing = glm::length(facing) > 0.0F ? glm::normalize(facing) : glm::vec2{0.0F, -1.0F};
  tackle_.bobber.velocity = glm::vec3{facing.x, 0.0F, facing.y} * static_cast<float>(speed);
  core::logDebug("[port:fishing] FISH_tickRod release (fish.c:3866): power {} speed {}", power,
                 speed);
  frame_.sound(frame_.setup.rules.sounds.cast);
  rod_.to(RodState::Flying);
}

void RodCasting::splash() {
  tackle_.baitShown = false;
  tackle_.bobber.position.y = 0.0F;
  if (!frame_.onWater(tackle_.bobber.position)) {
    cast();
    return;
  }
  frame_.sound(frame_.setup.rules.sounds.splash);
  bobber().command(SinkCommand);
  tackle_.bobber.mode = 0;
  rod_.to(RodState::Waiting);
}

void RodCasting::showCatch() {
  bobber().moveBaitToHand(0.0F);
  FishingEvent event{.kind = FishingEventKind::FishCaught,
                     .value = rod_.bait,
                     .fishKind = rod_.caughtKind,
                     .size = rod_.caughtSize};
  event.position = tackle_.baitPosition;
  frame_.out.events.push_back(event);
  frame_.sound(frame_.setup.rules.sounds.item);
  finish();
}

void RodCasting::finish() {
  frame_.animate(HoldRodAnimation);
  bobber().command(ToHandCommand);
  tackle_.bobber.mode = 1;
  tackle_.lineShown = true;
  frame_.out.playerRotation = 0;
  tackle_.baitShown = true;
  bobber().moveBaitToHand(0.0F);
  rod_.to(RodState::Ending);
}

void RodCasting::end() {
  frame_.animate(StandAnimation);
  rod_.state = RodState::Off;
  tackle_.lineShown = false;
  tackle_.bobberShown = false;
  tackle_.baitShown = false;
  // FISH_closeBaitMenuIfOpen.
  rod_.baitMenuOpen = false;
  rod_.tension = {};
  tackle_.animation.reset();
  // FISH_endFishing: FISH_applySavedCameraScroll and setCameraFollowPlayer. The field's camera
  // centres the player, who has not moved, which is where the view was when the rod came out.
  scene_.camera.reset();
  frame_.emit(FishingEventKind::Ended);
}

} // namespace dwe::game::fishing
