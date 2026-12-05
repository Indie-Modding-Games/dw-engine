#include "steps/HookedFishFight.hpp"

#include <CoreLog.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <span>
#include <utility>
#include <vector>

#include "fishing_math.hpp"
#include "steps/BobberMotion.hpp"
#include "steps/FishPopulation.hpp"

// The bites and the hooked fish of the fishing (fish.c).
namespace dwe::game::fishing {

namespace {

// FISH_tickHookedFish: how far ahead a hooked fish looks for the shore, and how often it tries
// another way; the ripple that scares the other fish while one fights.
constexpr float ShoreProbe = 300.0F;
constexpr int ShoreTries = 30;
constexpr float FightScare = 700.0F;
constexpr float MaxNibbleStep = 10.0F;
constexpr float MinNibbleDistance = 4.0F;
constexpr std::int32_t NibbleHint = 20;
constexpr std::int32_t HintRoll = 20;
constexpr std::int32_t StruggleTurn = 0x384;
constexpr std::int32_t StruggleSoundRoll = 10;
constexpr std::int32_t TurnRoll = 10;
constexpr std::int32_t SplashRoll = 4;
constexpr std::int32_t PowerScale = 0x1000;
constexpr std::int32_t LongHold = 0x3d;
constexpr std::int32_t LongHoldEvery = 3;
constexpr std::int32_t RunRoll = 20;
constexpr std::int32_t RunRollBelow = 3;
constexpr std::int32_t TiredShare = 10;
constexpr std::int32_t TiredDivisor = 0xf;
constexpr std::int32_t FreshDivisor = 8;
constexpr Range RunSpeed{.min = 0x14, .max = 0x32};
constexpr Range RunTime{.min = 9, .max = 0x13};
constexpr std::int32_t RippleScaleUnit = 0x1000;
constexpr std::int32_t RippleSizeDivisor = 120;
constexpr float MaxLandingStep = 50.0F;
constexpr std::int32_t LandingSoundBelow = 6;

// The ripples a hooked fish leaves grow with its size.
std::int32_t rippleScale(const Fish& fish) {
  return (fish.size * RippleScaleUnit) / RippleSizeDivisor;
}

} // namespace

void HookedFishFight::hook(std::size_t index) {
  scene_.pond.markers.clear();
  Fish fish = scene_.pond.fish[index];
  scene_.pond.fish.erase(scene_.pond.fish.begin() + static_cast<std::ptrdiff_t>(index));
  fish.yaw = yawTowards(fish.position, scene_.tackle.bobber.position);
  fish.state = FishState::Nibbling;
  fish.framesOnState = 0;
  fish.animationPhase = 0;
  const HookRules& hook = frame_.setup.rules.hook;
  const HookTiming& timing = fish.size < hook.largeSize ? hook.small : hook.large;
  fight_.nibbleTime = frame_.roll(timing.nibble.min, timing.nibble.max);
  fight_.pullTime = timing.pull;
  fight_.power = fish.size + hook.powerBonus;
  fight_.powerMax = fight_.power + hook.powerMaxBonus;
  fight_.escaped = false;
  core::logDebug("[port:fishing] FISH_hookFish (fish.c:3115): kind {} size {} nibbles {} frames",
                 fish.kind, fish.size, fight_.nibbleTime);
  fight_.fish = fish;
}

void HookedFishFight::escapes() {
  if (!fight_.fish) {
    return;
  }
  Fish& fish = *fight_.fish;
  fight_.escaped = true;
  bobber().command(SinkCommand);
  fish.yaw = yawTowards(frame_.input.player, fish.position);
  fish.state = FishState::Escaping;
  fish.framesOnState = -1;
}

void HookedFishFight::grabbed() {
  if (!fight_.fish) {
    return;
  }
  fight_.fish->state = FishState::Struggling;
  fight_.fish->framesOnState = -1;
}

bool HookedFishFight::tryStrike() {
  if (fight_.fish && fight_.fish->state == FishState::Pulling &&
      fight_.fish->framesOnState < fight_.pullTime / 2) {
    grabbed();
    return true;
  }
  escapes();
  return false;
}

void HookedFishFight::steerFromShore() {
  if (!fight_.fish) {
    return;
  }
  Fish& fish = *fight_.fish;
  for (int i = 0; i < ShoreTries; ++i) {
    if (frame_.onWater(scene_.tackle.bobber.position + (forward(fish.yaw) * ShoreProbe))) {
      return;
    }
    if (const std::optional<glm::vec3> target = water().randomPointInSpot(fish.kind)) {
      fish.yaw = yawTowards(fish.position, *target);
    }
  }
}

void HookedFishFight::approachBobber(Fish& fish) const {
  const glm::vec3 offset = scene_.tackle.bobber.position - fish.position;
  const float distance = glm::length(glm::vec2{offset.x, offset.z});
  if (distance >= MinNibbleDistance) {
    fish.yaw = yawTowards(fish.position, scene_.tackle.bobber.position);
    fish.position += forward(fish.yaw) * std::clamp(distance, 1.0F, MaxNibbleStep);
  }
}

void HookedFishFight::tickNibbling(Fish& fish) {
  if (fish.framesOnState == fight_.nibbleTime) {
    bobber().command(BiteCommand);
    scene_.rod.baitEaten = true;
    frame_.emit(FishingEventKind::BaitEaten, scene_.rod.bait);
    fish.state = FishState::Pulling;
    fish.framesOnState = -1;
    return;
  }
  if (fish.size >= frame_.setup.rules.hook.largeSize) {
    if (frame_.roll(1, HintRoll) == 1) {
      bobber().command(BigNibbleCommand);
    }
  } else if (frame_.roll(1, HintRoll) == 1 &&
             fight_.nibbleTime - fish.framesOnState >= NibbleHint) {
    bobber().command(NibbleCommand);
  }
  approachBobber(fish);
}

void HookedFishFight::tickStruggling(Fish& fish) {
  if (frame_.roll(0, StruggleSoundRoll) == 0) {
    frame_.sound(frame_.setup.rules.sounds.struggle);
  }
  if (frame_.roll(1, TurnRoll) == 1) {
    fish.yaw = yawTowards(frame_.input.player, fish.position) +
               fromOriginalAngle(frame_.roll(-StruggleTurn, StruggleTurn));
  }
  if (frame_.roll(1, SplashRoll) == 1) {
    water().spawnRipple(0, fish.position, FightScare, fish.size / 2, rippleScale(fish));
    water().spawnRipple(0, fish.position + (forward(fish.yaw) * static_cast<float>(fish.size)),
                        FightScare, 0, fish.size / 2);
  }
  steerFromShore();
  const std::int32_t divisor =
      fight_.power <= fight_.powerMax / TiredShare ? TiredDivisor : FreshDivisor;
  // The original steps in whole units.
  const std::int32_t step = fish.speed / divisor;
  scene_.tackle.bobber.position += forward(fish.yaw) * static_cast<float>(step);
  fish.position = scene_.tackle.bobber.position;
  const bool check =
      scene_.rod.pressedFrames == -1 ||
      (scene_.rod.pressedFrames >= LongHold && scene_.rod.pressedFrames % LongHoldEvery == 0) ||
      frame_.roll(1, RunRoll) < RunRollBelow;
  if (check && frame_.roll(1, PowerScale) <= (fight_.power * PowerScale) / fight_.powerMax) {
    fish.yaw = yawTowards(frame_.input.player, fish.position) +
               fromOriginalAngle(frame_.roll(-StruggleTurn, StruggleTurn));
    fish.speed = frame_.roll(RunSpeed.min, RunSpeed.max);
    fight_.nibbleTime = frame_.roll(RunTime.min, RunTime.max);
    fish.state = FishState::Running;
    fish.framesOnState = -1;
  } else if (scene_.rod.state != RodState::Reeling) {
    escapes();
  }
}

void HookedFishFight::tickRunning(Fish& fish) {
  if (fish.framesOnState % 2 == 0) {
    fight_.power = std::clamp(fight_.power - 1, 0, fight_.powerMax);
  }
  if (frame_.roll(0, StruggleSoundRoll) == 0) {
    frame_.sound(frame_.setup.rules.sounds.run);
  }
  water().spawnRipple(0, fish.position, FightScare, 1, rippleScale(fish));
  steerFromShore();
  scene_.tackle.bobber.position += forward(fish.yaw) * static_cast<float>(fish.speed);
  fish.position = scene_.tackle.bobber.position;
  if (scene_.rod.state != RodState::Reeling) {
    escapes();
  } else if (fish.framesOnState >= fight_.nibbleTime) {
    grabbed();
  }
}

void HookedFishFight::tickLanding(Fish& fish) {
  const ReelStep step = reelStep(fish.position, frame_.input.player);
  fish.yaw = step.yaw;
  fish.position = step.position;
  water().spawnRipple(0, fish.position, FightScare, 1, rippleScale(fish));
  if (frame_.roll(1, TurnRoll) < LandingSoundBelow) {
    frame_.sound(frame_.setup.rules.sounds.run);
  }
}

void HookedFishFight::tick() {
  if (!fight_.fish) {
    return;
  }
  Fish& fish = *fight_.fish;
  switch (fish.state) {
  case FishState::Nibbling:
    tickNibbling(fish);
    break;
  case FishState::Pulling:
    approachBobber(fish);
    if (fish.framesOnState >= fight_.pullTime) {
      escapes();
    }
    break;
  case FishState::Struggling:
    tickStruggling(fish);
    break;
  case FishState::Running:
    tickRunning(fish);
    break;
  case FishState::Escaping:
    fish.position += forward(fish.yaw) * LeaveSpeed;
    fish.opacity = std::clamp(fish.opacity - FadeStep, 0, OpaqueFish);
    if (fish.opacity == 0) {
      fight_.fish.reset();
      return;
    }
    break;
  case FishState::Landing:
    tickLanding(fish);
    break;
  default:
    break;
  }
  ++fish.framesOnState;
  ++fish.animationPhase;
  if (fish.kind == SeaSerpentKind) {
    pushSeaSerpentTurn(fish.turns, fish.yaw);
  }
}

ReelStep reelStep(glm::vec3 fish, glm::vec3 player) {
  const float distance = std::clamp(groundDistance(player, fish), 0.0F, MaxLandingStep);
  const float yaw = yawTowards(fish, player);
  return {.yaw = yaw, .position = fish + (forward(yaw) * distance)};
}

} // namespace dwe::game::fishing
