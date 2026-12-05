#include <CoreLog.hpp>
#include <Fishing.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <utility>

#include "fishing_math.hpp"

// The rod's states, one step a frame (fish.c: FISH_tickRod).
namespace dwe::game::fishing {

namespace {

// The player's animations while fishing (FISH_tickRod: startAnimation).
constexpr std::int32_t TakeRodAnimation = 0x1b;
constexpr std::int32_t WindUpAnimation = 0x1d;
// FISH_tickRod: the player turns 0x40 a frame; the camera button throws at full power.
constexpr std::int32_t TurnStep = 0x40;
// The bobber swings from the rod before the throw.
constexpr float SwingGravity = 30.0F;
// FISH_moveBaitToRodTip: a catch flies to the hand this fast.
constexpr float CatchToHandSpeed = 40.0F;
// The messages after a lost line wait this many frames.
constexpr std::int32_t LostMessageFrame = 10;
// FISH_tickRod, state 0x11AF: the sea serpent is ashore within this distance of its target.
constexpr float SerpentAshore = 50.0F;
// The view follows a landed catch 32 a frame.
constexpr std::int32_t CatchPanRadius = 0x20;

} // namespace

void Fishing::tickChoosingBait() {
  if (framesOnState_ == 0) {
    // FISH_openBaitMenu: the screen lists the bag's food.
    baitMenuOpen_ = true;
    baitChosen_.reset();
    emit(FishingEventKind::OpenBaitMenu);
    return;
  }
  // FISH_isBaitMenuVisible: the rod waits on the choice.
  if (baitMenuOpen_) {
    return;
  }
  if (!baitChosen_ || !*baitChosen_) {
    toState(RodState::Ending);
    return;
  }
  bait_ = **baitChosen_;
  baitEaten_ = false;
  bobberShown_ = false;
  animate(TakeRodAnimation);
  toState(RodState::Readying);
}

void Fishing::tickAiming(std::int32_t turn) {
  const FishingInput& in = *input_;
  moveBaitToHand(0.0F);
  if (in.cameraHeld) {
    panWithDPad();
    return;
  }
  if (in.confirmPressed) {
    animate(WindUpAnimation);
    bobber_.mode = 2;
    bobber_.velocity = glm::vec3{0.0F};
    bobber_.lineLength = glm::length(bobber_.position - lineStart_);
    bobber_.gravity = SwingGravity;
    toState(RodState::WindingUp);
    return;
  }
  if (in.cancelPressed) {
    baitShown_ = false;
    toState(RodState::Ending);
    return;
  }
  out_.playerTurn += turn;
  panToBobber();
}

void Fishing::tickWindingUp() {
  const FishingInput& in = *input_;
  if (in.confirmPressed) {
    release();
    return;
  }
  if (in.cameraPressed) {
    framesOnState_ = rules_.cast.powerMax;
    release();
    return;
  }
  panToBobber();
  if (!in.animationPlaying) {
    cast();
  }
}

void Fishing::tickFlying() {
  const FishingInput& in = *input_;
  // The view jumps to keep the flying bobber in sight, then the d-pad may move it.
  panTo(bobber_.position, 0, BobberDeadZone);
  if (in.cameraHeld) {
    panWithDPad();
  } else {
    panToBobber();
  }
  if (in.confirmPressed) {
    bobber_.velocity.x = 0.0F;
    bobber_.velocity.z = 0.0F;
  }
  if (bobber_.position.y > 0.0F) {
    if (in.cancelPressed) {
      cast();
    }
    return;
  }
  splash();
}

void Fishing::tickHookedRod() {
  const FishingInput& in = *input_;
  panToBobber();
  if (hookedEscaped_ || !hooked_) {
    message(FishingMessage::BaitTaken);
    splash();
    return;
  }
  if (in.confirmPressed) {
    if (!tryStrike()) {
      message(baitEaten_ ? FishingMessage::TooLate : FishingMessage::TooSoon);
      splash();
      return;
    }
    message(FishingMessage::Hooked);
    tension_ = {.shown = true,
                .limit = rod_ == Rod::Amazing ? rules_.tension.amazingRodLimit
                                              : rules_.tension.oldRodLimit};
    pressedFrames_ = 0;
    toState(RodState::Reeling);
    return;
  }
  if (in.cancelPressed) {
    hookedEscapes();
    splash();
  }
}

void Fishing::tickLostLine() {
  if (framesOnState_ == LostMessageFrame) {
    sound(rules_.sounds.notice);
    if (state_ == RodState::LineCut) {
      message(FishingMessage::LineCut);
      toState(RodState::Ending);
    } else {
      message(FishingMessage::HookLost);
      splash();
    }
  }
}

void Fishing::tickSnagged() {
  baitShown_ = true;
  moveBaitToHand(0.0F);
  FishingEvent event{.kind = FishingEventKind::JunkCaught, .value = bait_};
  event.position = baitPosition_;
  out_.events.push_back(event);
  sound(rules_.sounds.item);
  finish();
}

void Fishing::tickSeaSerpentAshore() {
  if (panToPlayer()) {
    return;
  }
  if (hooked_ && groundDistance(input_->player, hooked_->position) >= SerpentAshore) {
    return;
  }
  const glm::vec3 ashore = hooked_ ? hooked_->position : bobber_.position;
  core::logDebug("[port:fishing] FISH_tamerTick (fish.c:4618): the sea serpent is ashore");
  hooked_.reset();
  endFishing();
  disabled_ = true;
  emitAt(FishingEventKind::SeaSerpentLanded, rules_.seaSerpent.sceneSection, ashore);
}

void Fishing::tickRod() {
  const FishingInput& in = *input_;
  const std::int32_t turn = (in.turnLeft ? -TurnStep : 0) + (in.turnRight ? TurnStep : 0);
  switch (state_) {
  case RodState::ToPlayer:
    if (!panToPlayer()) {
      toState(RodState::ChoosingBait);
    }
    break;
  case RodState::ChoosingBait:
    tickChoosingBait();
    break;
  case RodState::Readying:
    out_.playerTurn += turn;
    if (!in.animationPlaying) {
      bobberShown_ = true;
      cast();
    }
    break;
  case RodState::ToBobber:
    if (!panToBobber()) {
      toState(RodState::Aiming);
    }
    break;
  case RodState::Aiming:
    tickAiming(turn);
    break;
  case RodState::WindingUp:
    tickWindingUp();
    break;
  case RodState::Flying:
    tickFlying();
    break;
  case RodState::Waiting:
    waiting();
    break;
  case RodState::Hooked:
    tickHookedRod();
    break;
  case RodState::Reeling:
    reeling();
    break;
  case RodState::Landing: {
    const bool moving = moveBaitToHand(CatchToHandSpeed);
    bobber_.position = baitPosition_;
    const bool panning = panTo(bobber_.position, CatchPanRadius, BobberDeadZone);
    if (!moving && !panning) {
      showCatch();
    }
    break;
  }
  case RodState::Ending:
    if (!panToPlayer()) {
      endFishing();
    }
    break;
  case RodState::LineCut:
  case RodState::HookLost:
    tickLostLine();
    break;
  case RodState::Snagged:
    tickSnagged();
    break;
  case RodState::SeaSerpent:
    tickSeaSerpentAshore();
    return;
  case RodState::Off:
    return;
  }
  ++framesOnState_;
  tickBobber();
}

} // namespace dwe::game::fishing
