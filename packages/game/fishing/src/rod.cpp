#include <CoreLog.hpp>
#include <Fishing.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <utility>

#include "fishing_math.hpp"

// The rod, the bobber and the line (fish.c: FISH_tickRod, FISH_tickBobberPhysics,
// FISH_updateTension).
namespace dwe::game::fishing {

namespace {

// The player's animations while fishing (FISH_tickRod: startAnimation).
constexpr std::int32_t StandAnimation = 0;
constexpr std::int32_t HoldRodAnimation = 0x1c;
constexpr std::int32_t ThrowAnimation = 0x1e;
constexpr std::int32_t RestAnimation = 0x1f;
constexpr std::int32_t ReelAnimation = 0x20;
constexpr std::int32_t FightRestAnimation = 0x21;
constexpr std::int32_t FightReelAnimation = 0x22;

// The bobber flies after the throw (FISH_tickBobberPhysics), and a landed catch splashes.
constexpr float FlightGravity = 3.0F;
constexpr float LandedScare = 1.0F;
constexpr std::int32_t LandedSplashScale = 10;
// Reeling while fighting: the rod's pull doubled, less 1 to 10 by the fish's size, and half of it
// moves the bobber.
constexpr float FightPullScale = 2.0F;
constexpr Range FightPullLoss{.min = 1, .max = 10};
constexpr float FightPullShare = 0.5F;
// The tension level a fish pulls at, by whether it runs and whether the player reels.
constexpr std::int32_t HeldShift = 2;
// FISH_tickRod's camera: the view follows the bobber 16 pixels a frame and centres the player at
// the same speed; the d-pad moves it 5 a frame (FISH_panCameraWithDPad).
constexpr std::int32_t PanRadius = 0x10;
constexpr std::int32_t DPadStep = 5;

} // namespace

Fishing::Fishing(FishingRules rules, FishingTables tables, FishingPlace place)
    : rules_{rules}, tables_{std::move(tables)}, place_{std::move(place)} {}

void Fishing::emit(FishingEventKind kind, std::int32_t value) {
  out_.events.push_back({.kind = kind, .value = value});
}

void Fishing::emitAt(FishingEventKind kind, std::int32_t value, glm::vec3 position) {
  FishingEvent event{.kind = kind, .value = value};
  event.position = position;
  out_.events.push_back(event);
}

void Fishing::sound(std::int32_t sound) {
  emit(FishingEventKind::Sound, sound);
}

void Fishing::animate(std::int32_t animation) {
  emit(FishingEventKind::Animation, animation);
}

void Fishing::message(FishingMessage message) {
  // FISH_showTextBox's messages scroll the view to the bobber while they show.
  emitAt(FishingEventKind::Message, static_cast<std::int32_t>(message), bobber_.position);
}

std::optional<glm::vec3> Fishing::bait() const {
  if (!baitShown_) {
    return std::nullopt;
  }
  return baitPosition_;
}

// FISH_isWithinCastRange: within the map's cast range (plus `extra`) of the player on the ground.
bool Fishing::withinCastRange(glm::vec3 position, std::int32_t extra) const {
  return groundDistance(input_->player, position) <= static_cast<float>(place_.castRange + extra);
}

void Fishing::start(Rod rod) {
  rod_ = rod;
  core::logDebug("[port:fishing] FISH_loadFishing (fish.c:4551): the {} rod",
                 rod == Rod::Amazing ? "amazing" : "old");
  bobberShown_ = false;
  lineShown_ = false;
  baitShown_ = false;
  bobber_ = {};
  // FISH_clearBobberAnim.
  bobberAnimation_.reset();
  if (hooked_) {
    hookedEscaped_ = true;
    hooked_->state = FishState::Escaping;
    hooked_->yaw += std::numbers::pi_v<float>;
  }
  toState(RodState::ToPlayer);
}

void Fishing::chooseBait(std::optional<std::int32_t> bait) {
  // FISH_closeBaitMenu, from FISH_tickBaitMenu's choice or cancel.
  baitMenuOpen_ = false;
  baitChosen_ = bait;
}

FishingOutput Fishing::tick(const FishingInput& input, const FishingView& view,
                            ruleset::Random& random) {
  input_ = &input;
  view_ = &view;
  random_ = &random;
  out_ = {};
  previousLineStart_ = lineStart_;
  lineStart_ = input.lineStart;
  if (std::exchange(throwFromTip_, false) && state_ == RodState::Flying) {
    bobber_.position += lineStart_ - previousLineStart_;
  }
  if (!disabled_) {
    if (state_ != RodState::Off) {
      if (!camera_) {
        // FISH_enableCameraControl: the view stays where the field left it until the rod moves it.
        camera_ = view.viewCentre();
      }
      tickRod();
    }
    tickWater();
  }
  ++frame_;
  input_ = nullptr;
  view_ = nullptr;
  random_ = nullptr;
  return std::exchange(out_, {});
}

void Fishing::toState(RodState state) {
  state_ = state;
  framesOnState_ = -1;
}

void Fishing::giveUp() {
  if (!input_->hasBait) {
    toState(RodState::Ending);
    return;
  }
  animate(StandAnimation);
  bobberShown_ = false;
  // FISH_clearBaitSprite (FISH_hideBaitSprite).
  baitShown_ = false;
  // FISH_initBobberAnim.
  bobberAnimation_.reset();
  lineShown_ = false;
  bobber_.mode = 0;
  toState(RodState::ToPlayer);
}

void Fishing::cast() {
  bobber_.position = input_->bobberRest;
  if (baitEaten_) {
    giveUp();
    return;
  }
  animate(HoldRodAnimation);
  bobberCommand(ToHandCommand);
  bobber_.mode = 1;
  lineShown_ = true;
  baitShown_ = true;
  moveBaitToHand(0.0F);
  toState(RodState::ToBobber);
}

void Fishing::release() {
  animate(ThrowAnimation);
  const std::int32_t power = framesOnState_ + rules_.cast.powerBonus;
  bobber_.mode = 3;
  bobber_.position = lineStart_;
  throwFromTip_ = true;
  bobber_.lineLength = 0.0F;
  bobber_.gravity = FlightGravity;
  const std::int32_t speed = remapClamped(
      power, {.min = 0, .max = rules_.cast.powerMax},
      {.min = rules_.cast.minSpeed,
       .max = rod_ == Rod::Amazing ? rules_.cast.amazingRodSpeed : rules_.cast.oldRodSpeed});
  glm::vec2 facing{input_->playerFacing.x, input_->playerFacing.z};
  facing = glm::length(facing) > 0.0F ? glm::normalize(facing) : glm::vec2{0.0F, -1.0F};
  bobber_.velocity = glm::vec3{facing.x, 0.0F, facing.y} * static_cast<float>(speed);
  core::logDebug("[port:fishing] FISH_tickRod release (fish.c:3866): power {} speed {}", power,
                 speed);
  sound(rules_.sounds.cast);
  toState(RodState::Flying);
}

void Fishing::splash() {
  baitShown_ = false;
  bobber_.position.y = 0.0F;
  if (!onWater(bobber_.position)) {
    cast();
    return;
  }
  sound(rules_.sounds.splash);
  bobberCommand(SinkCommand);
  bobber_.mode = 0;
  toState(RodState::Waiting);
}

void Fishing::reelBobber(float scale, float minus, float share) {
  const glm::vec3 toTip = lineStart_ - bobber_.position;
  const glm::vec2 heading{toTip.x, toTip.z};
  if (glm::length(heading) <= 0.0F) {
    return;
  }
  const glm::vec2 direction = glm::normalize(heading);
  const glm::vec3 moved = lineStart_ - previousLineStart_;
  const float pull = (std::trunc(glm::dot(glm::vec2{moved.x, moved.z}, direction)) * scale) - minus;
  if (pull > 0.0F) {
    bobber_.position += glm::vec3{direction.x, 0.0F, direction.y} * std::trunc(pull * share);
  }
}

void Fishing::checkBobber() {
  if (!onWater(bobber_.position) || withinCastRange(bobber_.position, 0)) {
    cast();
    return;
  }
  // With the camera button held the d-pad moves the view and Cancel waits.
  if (input_->cameraHeld) {
    panWithDPad();
    return;
  }
  panToBobber();
  if (input_->cancelPressed) {
    cast();
  }
}

void Fishing::waiting() {
  const FishingInput& in = *input_;
  if (in.confirmHeld) {
    if (in.confirmPressed || !in.animationPlaying) {
      animate(ReelAnimation);
    }
    reelBobber(1.0F, 0.0F, 1.0F);
    const JunkRules& junk = rules_.junk;
    if (baitEaten_ && !tables_.junk.empty() && framesOnState_ >= junk.after && junk.every != 0 &&
        framesOnState_ % junk.every == 0 && roll(1, junk.roll) <= junk.chance) {
      const std::int32_t r = roll(0, junk.pick);
      const auto found =
          std::ranges::find_if(tables_.junk, [r](const JunkItem& j) { return r <= j.upTo; });
      bait_ = found == tables_.junk.end() ? tables_.junk.back().item : found->item;
      core::logDebug("[port:fishing] FISH_tickRod (fish.c:3984): item {} got stuck on the hook",
                     bait_);
      sound(rules_.sounds.lost);
      message(FishingMessage::Snagged);
      toState(RodState::Snagged);
      return;
    }
  } else {
    if (in.confirmReleased || !in.animationPlaying) {
      animate(RestAnimation);
    }
    if (!baitEaten_) {
      if (const std::optional<std::size_t> fish = findFishToBite()) {
        hookFish(*fish);
        toState(RodState::Hooked);
        return;
      }
    }
  }
  checkBobber();
}

std::int32_t Fishing::updateTension() {
  const TensionRules& rules = rules_.tension;
  const std::int32_t size = hooked_ ? hooked_->size : rules.sizes.min;
  const bool running = hooked_ && hooked_->state == FishState::Running;
  const std::int32_t pull = (pressedFrames_ > 0 ? HeldShift : 0) + (running ? 1 : 0);
  const std::array<Range, 4> deltas{rules.slack, rules.fishRunning, rules.held, rules.heldRunning};
  tension_.level += remapClamped(size, rules.sizes, deltas[static_cast<std::size_t>(pull)]);
  tension_.level = std::clamp(tension_.level, -tension_.limit, tension_.limit);
  tension_.color = tensionColor(tension_.level, tension_.limit);
  if (tension_.level == -tension_.limit) {
    return 2;
  }
  if (tension_.level == tension_.limit) {
    const std::int32_t steps =
        rules.snapSteps.max + 1 - remapClamped(size, rules.sizes, rules.snapSteps);
    if (++tension_.framesAtLimit == steps * rules.snapFramesPerStep) {
      return 1;
    }
  } else {
    tension_.framesAtLimit = 0;
  }
  return 0;
}

void Fishing::reeling() {
  const FishingInput& in = *input_;
  if (!hooked_) {
    tension_ = {};
    splash();
    return;
  }
  const std::int32_t hookedSize = hooked_->size;
  if (in.confirmHeld) {
    pressedFrames_ = std::max(pressedFrames_, 0) + 1;
    if (in.confirmPressed || !in.animationPlaying) {
      animate(FightReelAnimation);
    }
    reelBobber(FightPullScale,
               static_cast<float>(remapClamped(hookedSize, rules_.tension.sizes, FightPullLoss)),
               FightPullShare);
  } else {
    pressedFrames_ = std::min(pressedFrames_, 0) - 1;
    if (in.confirmReleased) {
      animate(FightRestAnimation);
    }
  }
  const std::optional<glm::vec2> screen = visibleScreen(bobber_.position);
  if ((screen && !isWaterOnScreen(*screen)) || withinCastRange(bobber_.position, hookedSize)) {
    landed();
    return;
  }
  switch (updateTension()) {
  case 1:
    hookedEscapes();
    tension_ = {};
    sound(rules_.sounds.lost);
    lineShown_ = false;
    bobberCommand(LostCommand);
    toState(RodState::LineCut);
    return;
  case 2:
    hookedEscapes();
    tension_ = {};
    sound(rules_.sounds.lost);
    lineShown_ = true;
    bobberCommand(LostCommand);
    toState(RodState::HookLost);
    return;
  default:
    break;
  }
  if (in.cancelPressed) {
    hookedEscapes();
    tension_ = {};
    splash();
    return;
  }
  if (in.cameraHeld) {
    panWithDPad();
  } else {
    panToBobber();
  }
}

void Fishing::landed() {
  tension_ = {};
  if (!hooked_) {
    return;
  }
  if (hooked_->kind == SeaSerpentKind) {
    hooked_->state = FishState::Landing;
    hooked_->framesOnState = -1;
    toState(RodState::SeaSerpent);
    return;
  }
  caughtKind_ = hooked_->kind;
  caughtSize_ = hooked_->size;
  bait_ = tables_.kinds[static_cast<std::size_t>(caughtKind_)].item;
  hooked_.reset();
  core::logDebug("[port:fishing] FISH_tickRod landed (fish.c:4166): kind {} size {}", caughtKind_,
                 caughtSize_);
  sound(rules_.sounds.landed);
  baitShown_ = true;
  baitPosition_ = bobber_.position;
  spawnRipple(0, bobber_.position, LandedScare, 0, place_.splash * LandedSplashScale);
  bobber_.mode = 0;
  toState(RodState::Landing);
}

void Fishing::showCatch() {
  moveBaitToHand(0.0F);
  FishingEvent event{.kind = FishingEventKind::FishCaught,
                     .value = bait_,
                     .fishKind = caughtKind_,
                     .size = caughtSize_};
  event.position = baitPosition_;
  out_.events.push_back(event);
  sound(rules_.sounds.item);
  finish();
}

void Fishing::finish() {
  animate(HoldRodAnimation);
  bobberCommand(ToHandCommand);
  bobber_.mode = 1;
  lineShown_ = true;
  out_.playerRotation = 0;
  baitShown_ = true;
  moveBaitToHand(0.0F);
  toState(RodState::Ending);
}

void Fishing::endFishing() {
  animate(StandAnimation);
  state_ = RodState::Off;
  lineShown_ = false;
  bobberShown_ = false;
  baitShown_ = false;
  // FISH_closeBaitMenuIfOpen.
  baitMenuOpen_ = false;
  tension_ = {};
  bobberAnimation_.reset();
  // FISH_endFishing: FISH_applySavedCameraScroll and setCameraFollowPlayer. The field's camera
  // centres the player, who has not moved, which is where the view was when the rod came out.
  camera_.reset();
  emit(FishingEventKind::Ended);
}

bool Fishing::panTo(glm::vec3 world, std::int32_t radius, glm::ivec2 deadZone) {
  if (!camera_) {
    return false;
  }
  const std::optional<glm::vec2> screen = view_->toScreen(world);
  if (!screen) {
    return false;
  }
  const glm::ivec2 target{static_cast<std::int32_t>(std::lround(screen->x)),
                          static_cast<std::int32_t>(std::lround(screen->y))};
  const std::optional<glm::ivec2> next =
      panCameraTo(*camera_, target, view_->viewRange(), radius, deadZone);
  if (!next) {
    return false;
  }
  camera_ = *next;
  return true;
}

bool Fishing::panToBobber() {
  return panTo(bobber_.position, PanRadius, BobberDeadZone);
}

// The pan back to the player (FISH_panCameraToTamer): the feet in the middle, no dead zone.
bool Fishing::panToPlayer() {
  return panTo(input_->player, PanRadius, glm::ivec2{0});
}

void Fishing::panWithDPad() {
  if (!camera_) {
    return;
  }
  const glm::ivec2 direction{(input_->turnRight ? 1 : 0) - (input_->turnLeft ? 1 : 0),
                             (input_->lookDown ? 1 : 0) - (input_->lookUp ? 1 : 0)};
  if (const std::optional<glm::ivec2> next =
          panCameraWithDPad(*camera_, direction, view_->viewRange(), DPadStep)) {
    camera_ = *next;
  }
}

void Fishing::scrollToNotice(glm::vec3 target, const FishingView& view) {
  if (!camera_) {
    return;
  }
  if (const std::optional<glm::vec2> screen = view.toScreen(target)) {
    const glm::ivec2 point{static_cast<std::int32_t>(std::lround(screen->x)),
                           static_cast<std::int32_t>(std::lround(screen->y))};
    if (const std::optional<glm::ivec2> next =
            panCameraTo(*camera_, point, view.viewRange(), PanRadius, glm::ivec2{0})) {
      camera_ = *next;
    }
  }
}

} // namespace dwe::game::fishing
