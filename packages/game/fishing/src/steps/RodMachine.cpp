#include "steps/RodMachine.hpp"

#include <CoreLog.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <utility>

#include "fishing_math.hpp"
#include "steps/BobberMotion.hpp"
#include "steps/HookedFishFight.hpp"
#include "steps/RodCasting.hpp"
#include "steps/RodReeling.hpp"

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

FishingCamera RodMachine::camera() {
  return {scene_.camera, frame_.view};
}

RodCasting RodMachine::casting() {
  return {scene_, frame_};
}

void RodMachine::message(FishingMessage message) {
  frame_.message(message, tackle_.bobber.position);
}

void RodMachine::tickChoosingBait() {
  if (rod_.framesOnState == 0) {
    // FISH_openBaitMenu: the screen lists the bag's food.
    rod_.baitMenuOpen = true;
    rod_.baitChosen.reset();
    frame_.emit(FishingEventKind::OpenBaitMenu);
    return;
  }
  // FISH_isBaitMenuVisible: the rod waits on the choice.
  if (rod_.baitMenuOpen) {
    return;
  }
  if (!rod_.baitChosen || !*rod_.baitChosen) {
    rod_.to(RodState::Ending);
    return;
  }
  rod_.bait = **rod_.baitChosen;
  rod_.baitEaten = false;
  tackle_.bobberShown = false;
  frame_.animate(TakeRodAnimation);
  rod_.to(RodState::Readying);
}

void RodMachine::tickAiming(std::int32_t turn) {
  const FishingInput& in = frame_.input;
  BobberMotion{scene_, frame_}.moveBaitToHand(0.0F);
  if (in.cameraHeld) {
    camera().panWithDPad(frame_.input);
    return;
  }
  if (in.confirmPressed) {
    frame_.animate(WindUpAnimation);
    tackle_.bobber.mode = 2;
    tackle_.bobber.velocity = glm::vec3{0.0F};
    tackle_.bobber.lineLength = glm::length(tackle_.bobber.position - tackle_.lineStart);
    tackle_.bobber.gravity = SwingGravity;
    rod_.to(RodState::WindingUp);
    return;
  }
  if (in.cancelPressed) {
    tackle_.baitShown = false;
    rod_.to(RodState::Ending);
    return;
  }
  frame_.out.playerTurn += turn;
  camera().follow(tackle_.bobber.position);
}

void RodMachine::tickWindingUp() {
  const FishingInput& in = frame_.input;
  if (in.confirmPressed) {
    casting().release();
    return;
  }
  if (in.cameraPressed) {
    rod_.framesOnState = frame_.setup.rules.cast.powerMax;
    casting().release();
    return;
  }
  camera().follow(tackle_.bobber.position);
  if (!in.animationPlaying) {
    casting().cast();
  }
}

void RodMachine::tickFlying() {
  const FishingInput& in = frame_.input;
  // The view jumps to keep the flying bobber in sight, then the d-pad may move it.
  camera().panTo(tackle_.bobber.position, 0, BobberDeadZone);
  if (in.cameraHeld) {
    camera().panWithDPad(frame_.input);
  } else {
    camera().follow(tackle_.bobber.position);
  }
  if (in.confirmPressed) {
    tackle_.bobber.velocity.x = 0.0F;
    tackle_.bobber.velocity.z = 0.0F;
  }
  if (tackle_.bobber.position.y > 0.0F) {
    if (in.cancelPressed) {
      casting().cast();
    }
    return;
  }
  casting().splash();
}

void RodMachine::tickHookedRod() {
  const FishingInput& in = frame_.input;
  camera().follow(tackle_.bobber.position);
  if (scene_.fight.escaped || !scene_.fight.fish) {
    message(FishingMessage::BaitTaken);
    casting().splash();
    return;
  }
  if (in.confirmPressed) {
    if (!HookedFishFight{scene_, frame_}.tryStrike()) {
      message(rod_.baitEaten ? FishingMessage::TooLate : FishingMessage::TooSoon);
      casting().splash();
      return;
    }
    message(FishingMessage::Hooked);
    const TensionRules& tension = frame_.setup.rules.tension;
    rod_.tension = {.shown = true,
                    .limit =
                        (rod_.rod == Rod::Amazing ? tension.amazingRodLimit : tension.oldRodLimit) +
                        frame_.setup.boosts.lineBonus};
    rod_.pressedFrames = 0;
    rod_.to(RodState::Reeling);
    return;
  }
  if (in.cancelPressed) {
    HookedFishFight{scene_, frame_}.escapes();
    casting().splash();
  }
}

void RodMachine::tickLostLine() {
  if (rod_.framesOnState == LostMessageFrame) {
    frame_.sound(frame_.setup.rules.sounds.notice);
    if (rod_.state == RodState::LineCut) {
      message(FishingMessage::LineCut);
      rod_.to(RodState::Ending);
    } else {
      message(FishingMessage::HookLost);
      casting().splash();
    }
  }
}

void RodMachine::tickSnagged() {
  tackle_.baitShown = true;
  BobberMotion{scene_, frame_}.moveBaitToHand(0.0F);
  FishingEvent event{.kind = FishingEventKind::JunkCaught, .value = rod_.bait};
  event.position = tackle_.baitPosition;
  frame_.out.events.push_back(event);
  frame_.sound(frame_.setup.rules.sounds.item);
  casting().finish();
}

// The catch flies to the hand with the view after it, then shows.
void RodMachine::tickLanding() {
  const bool moving = BobberMotion{scene_, frame_}.moveBaitToHand(CatchToHandSpeed);
  tackle_.bobber.position = tackle_.baitPosition;
  const bool panning = camera().panTo(tackle_.bobber.position, CatchPanRadius, BobberDeadZone);
  if (!moving && !panning) {
    casting().showCatch();
  }
}

void RodMachine::tickSeaSerpentAshore() {
  if (camera().centreOn(frame_.input.player)) {
    return;
  }
  if (scene_.fight.fish &&
      groundDistance(frame_.input.player, scene_.fight.fish->position) >= SerpentAshore) {
    return;
  }
  const glm::vec3 ashore =
      scene_.fight.fish ? scene_.fight.fish->position : tackle_.bobber.position;
  core::logDebug("[port:fishing] FISH_tamerTick (fish.c:4618): the sea serpent is ashore");
  scene_.fight.fish.reset();
  casting().end();
  scene_.disabled = true;
  frame_.emitAt(FishingEventKind::SeaSerpentLanded, frame_.setup.rules.seaSerpent.sceneSection,
                ashore);
}

void RodMachine::tick() {
  const FishingInput& in = frame_.input;
  const std::int32_t turn = (in.turnLeft ? -TurnStep : 0) + (in.turnRight ? TurnStep : 0);
  switch (rod_.state) {
  case RodState::ToPlayer:
    if (!camera().centreOn(frame_.input.player)) {
      rod_.to(RodState::ChoosingBait);
    }
    break;
  case RodState::ChoosingBait:
    tickChoosingBait();
    break;
  case RodState::Readying:
    frame_.out.playerTurn += turn;
    if (!in.animationPlaying) {
      tackle_.bobberShown = true;
      casting().cast();
    }
    break;
  case RodState::ToBobber:
    if (!camera().follow(tackle_.bobber.position)) {
      rod_.to(RodState::Aiming);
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
    RodReeling{scene_, frame_}.waiting();
    break;
  case RodState::Hooked:
    tickHookedRod();
    break;
  case RodState::Reeling:
    RodReeling{scene_, frame_}.reeling();
    break;
  case RodState::Landing:
    tickLanding();
    break;
  case RodState::Ending:
    if (!camera().centreOn(frame_.input.player)) {
      casting().end();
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
  ++rod_.framesOnState;
  BobberMotion{scene_, frame_}.tick();
}

} // namespace dwe::game::fishing
