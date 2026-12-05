#include "steps/RodReeling.hpp"

#include <CoreLog.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <optional>

#include "fishing_math.hpp"
#include "steps/BobberMotion.hpp"
#include "steps/FishPopulation.hpp"
#include "steps/FishingCamera.hpp"
#include "steps/RodCasting.hpp"

// The wait for a bite and the fight on the line (fish.c: FISH_tickRod, FISH_updateTension).
namespace dwe::game::fishing {

namespace {

// The player's animations while fishing (FISH_tickRod: startAnimation).
constexpr std::int32_t RestAnimation = 0x1f;
constexpr std::int32_t ReelAnimation = 0x20;
constexpr std::int32_t FightRestAnimation = 0x21;
constexpr std::int32_t FightReelAnimation = 0x22;
// A landed catch splashes.
constexpr float LandedScare = 1.0F;
constexpr std::int32_t LandedSplashScale = 10;
// Reeling while fighting: the rod's pull doubled, less 1 to 10 by the fish's size, and half of it
// moves the bobber.
constexpr float FightPullScale = 2.0F;
constexpr Range FightPullLoss{.min = 1, .max = 10};
constexpr float FightPullShare = 0.5F;
// The tension level a fish pulls at, by whether it runs and whether the player reels.
constexpr std::int32_t HeldShift = 2;

} // namespace

HookedFishFight RodReeling::fight() {
  return {scene_, frame_};
}

bool RodReeling::followBobber() {
  if (frame_.input.cameraHeld) {
    FishingCamera{scene_.camera, frame_.view}.panWithDPad(frame_.input);
    return false;
  }
  FishingCamera{scene_.camera, frame_.view}.follow(tackle_.bobber.position);
  return true;
}

void RodReeling::reelBobber(float scale, float minus, float share) {
  const glm::vec3 toTip = tackle_.lineStart - tackle_.bobber.position;
  const glm::vec2 heading{toTip.x, toTip.z};
  if (glm::length(heading) <= 0.0F) {
    return;
  }
  const glm::vec2 direction = glm::normalize(heading);
  const glm::vec3 moved = tackle_.lineStart - tackle_.previousLineStart;
  const float pull = (std::trunc(glm::dot(glm::vec2{moved.x, moved.z}, direction)) * scale) - minus;
  if (pull > 0.0F) {
    tackle_.bobber.position += glm::vec3{direction.x, 0.0F, direction.y} * std::trunc(pull * share);
  }
}

void RodReeling::checkBobber() {
  if (!frame_.onWater(tackle_.bobber.position) ||
      frame_.withinCastRange(tackle_.bobber.position, 0)) {
    RodCasting{scene_, frame_}.cast();
    return;
  }
  // With the camera button held the d-pad moves the view and Cancel waits.
  if (followBobber() && frame_.input.cancelPressed) {
    RodCasting{scene_, frame_}.cast();
  }
}

void RodReeling::waiting() {
  const FishingInput& in = frame_.input;
  if (in.confirmHeld) {
    if (in.confirmPressed || !in.animationPlaying) {
      frame_.animate(ReelAnimation);
    }
    reelBobber(1.0F, 0.0F, 1.0F);
    const JunkRules& junk = frame_.setup.rules.junk;
    if (rod_.baitEaten && !frame_.setup.tables.junk.empty() && rod_.framesOnState >= junk.after &&
        junk.every != 0 && rod_.framesOnState % junk.every == 0 &&
        frame_.roll(1, junk.roll) <= junk.chance) {
      const std::int32_t r = frame_.roll(0, junk.pick);
      const auto found = std::ranges::find_if(frame_.setup.tables.junk,
                                              [r](const JunkItem& j) { return r <= j.upTo; });
      rod_.bait = found == frame_.setup.tables.junk.end() ? frame_.setup.tables.junk.back().item
                                                          : found->item;
      core::logDebug("[port:fishing] FISH_tickRod (fish.c:3984): item {} got stuck on the hook",
                     rod_.bait);
      frame_.sound(frame_.setup.rules.sounds.lost);
      frame_.message(FishingMessage::Snagged, tackle_.bobber.position);
      rod_.to(RodState::Snagged);
      return;
    }
  } else {
    if (in.confirmReleased || !in.animationPlaying) {
      frame_.animate(RestAnimation);
    }
    if (!rod_.baitEaten) {
      if (const std::optional<std::size_t> fish = FishPopulation{scene_, frame_}.findFishToBite()) {
        fight().hook(*fish);
        rod_.to(RodState::Hooked);
        return;
      }
    }
  }
  checkBobber();
}

std::int32_t RodReeling::updateTension() {
  const TensionRules& rules = frame_.setup.rules.tension;
  const std::int32_t size = scene_.fight.fish ? scene_.fight.fish->size : rules.sizes.min;
  const bool running = scene_.fight.fish && scene_.fight.fish->state == FishState::Running;
  const std::int32_t pull = (rod_.pressedFrames > 0 ? HeldShift : 0) + (running ? 1 : 0);
  const std::array<Range, 4> deltas{rules.slack, rules.fishRunning, rules.held, rules.heldRunning};
  rod_.tension.level += remapClamped(size, rules.sizes, deltas[static_cast<std::size_t>(pull)]);
  rod_.tension.level = std::clamp(rod_.tension.level, -rod_.tension.limit, rod_.tension.limit);
  rod_.tension.color = tensionColor(rod_.tension.level, rod_.tension.limit);
  if (rod_.tension.level == -rod_.tension.limit) {
    return 2;
  }
  if (rod_.tension.level == rod_.tension.limit) {
    const std::int32_t steps =
        rules.snapSteps.max + 1 - remapClamped(size, rules.sizes, rules.snapSteps);
    if (++rod_.tension.framesAtLimit == steps * rules.snapFramesPerStep) {
      return 1;
    }
  } else {
    rod_.tension.framesAtLimit = 0;
  }
  return 0;
}

void RodReeling::reeling() {
  const FishingInput& in = frame_.input;
  if (!scene_.fight.fish) {
    rod_.tension = {};
    RodCasting{scene_, frame_}.splash();
    return;
  }
  const std::int32_t hookedSize = scene_.fight.fish->size;
  if (in.confirmHeld) {
    rod_.pressedFrames = std::max(rod_.pressedFrames, 0) + 1;
    if (in.confirmPressed || !in.animationPlaying) {
      frame_.animate(FightReelAnimation);
    }
    reelBobber(FightPullScale,
               static_cast<float>(
                   remapClamped(hookedSize, frame_.setup.rules.tension.sizes, FightPullLoss)),
               FightPullShare);
  } else {
    rod_.pressedFrames = std::min(rod_.pressedFrames, 0) - 1;
    if (in.confirmReleased) {
      frame_.animate(FightRestAnimation);
    }
  }
  const std::optional<glm::vec2> screen = frame_.visibleScreen(tackle_.bobber.position);
  if ((screen && !frame_.isWaterOnScreen(*screen)) ||
      frame_.withinCastRange(tackle_.bobber.position, hookedSize)) {
    landed();
    return;
  }
  switch (updateTension()) {
  case 1:
    fight().escapes();
    rod_.tension = {};
    frame_.sound(frame_.setup.rules.sounds.lost);
    tackle_.lineShown = false;
    BobberMotion{scene_, frame_}.command(LostCommand);
    rod_.to(RodState::LineCut);
    return;
  case 2:
    fight().escapes();
    rod_.tension = {};
    frame_.sound(frame_.setup.rules.sounds.lost);
    tackle_.lineShown = true;
    BobberMotion{scene_, frame_}.command(LostCommand);
    rod_.to(RodState::HookLost);
    return;
  default:
    break;
  }
  if (in.cancelPressed) {
    fight().escapes();
    rod_.tension = {};
    RodCasting{scene_, frame_}.splash();
    return;
  }
  followBobber();
}

void RodReeling::landed() {
  rod_.tension = {};
  if (!scene_.fight.fish) {
    return;
  }
  if (scene_.fight.fish->kind == SeaSerpentKind) {
    scene_.fight.fish->state = FishState::Landing;
    scene_.fight.fish->framesOnState = -1;
    rod_.to(RodState::SeaSerpent);
    return;
  }
  rod_.caughtKind = scene_.fight.fish->kind;
  rod_.caughtSize = scene_.fight.fish->size;
  rod_.bait = frame_.setup.tables.kinds[static_cast<std::size_t>(rod_.caughtKind)].item;
  scene_.fight.fish.reset();
  core::logDebug("[port:fishing] FISH_tickRod landed (fish.c:4166): kind {} size {}",
                 rod_.caughtKind, rod_.caughtSize);
  frame_.sound(frame_.setup.rules.sounds.landed);
  tackle_.baitShown = true;
  tackle_.baitPosition = tackle_.bobber.position;
  FishPopulation{scene_, frame_}.spawnRipple(0, tackle_.bobber.position, LandedScare, 0,
                                             frame_.setup.place.splash * LandedSplashScale);
  tackle_.bobber.mode = 0;
  rod_.to(RodState::Landing);
}

} // namespace dwe::game::fishing
