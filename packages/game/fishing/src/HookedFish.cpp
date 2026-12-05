#include <CoreLog.hpp>
#include <Fishing.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <span>
#include <utility>
#include <vector>

#include "fishing_math.hpp"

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

// The bite chance of a fish kind for the bait's row of the table; 0 when either is out of it.
std::int32_t baitChance(const FishingTables& tables, std::int32_t row, std::int32_t kind) {
  if (row < 0 || std::cmp_greater_equal(row, tables.biteChances.size())) {
    return 0;
  }
  const auto& chances = tables.biteChances[static_cast<std::size_t>(row)];
  return std::cmp_less(kind, chances.size()) ? chances[static_cast<std::size_t>(kind)] : 0;
}

// The ripples a hooked fish leaves grow with its size.
std::int32_t rippleScale(const Fish& fish) {
  return (fish.size * RippleScaleUnit) / RippleSizeDivisor;
}

} // namespace

std::optional<std::size_t> Fishing::findFishToBite() {
  if (hooked_) {
    return std::nullopt;
  }
  const BiteRules& bites = rules_.bites;
  const std::int32_t row = bait_ - tables_.firstBait;
  for (std::size_t i = 0; i < pool_.size(); ++i) {
    const Fish& fish = pool_[i];
    if (groundDistance(fish.position, bobber_.position) > static_cast<float>(bites.reach)) {
      continue;
    }
    std::int32_t chance = 0;
    if (fish.kind == SeaSerpentKind) {
      if (frame_ % static_cast<std::uint32_t>(std::max(rules_.seaSerpent.biteEvery, 1)) != 0) {
        continue;
      }
      chance = rules_.seaSerpent.biteChance;
    } else {
      if (frame_ % static_cast<std::uint32_t>(std::max(bites.every, 1)) != 0 ||
          (fish.state != FishState::Idle && fish.state != FishState::Swimming)) {
        continue;
      }
      chance = baitChance(tables_, row, fish.kind);
    }
    markers_.spawn(chance != 0, fish.position);
    emitAt(FishingEventKind::Marker, chance == 0 ? 0 : 1, fish.position);
    if (chance < roll(1, 100)) {
      continue;
    }
    return i;
  }
  return std::nullopt;
}

void Fishing::hookFish(std::size_t index) {
  markers_.clear();
  Fish fish = pool_[index];
  pool_.erase(pool_.begin() + static_cast<std::ptrdiff_t>(index));
  fish.yaw = yawTowards(fish.position, bobber_.position);
  fish.state = FishState::Nibbling;
  fish.framesOnState = 0;
  fish.animationPhase = 0;
  const HookRules& hook = rules_.hook;
  const HookTiming& timing = fish.size < hook.largeSize ? hook.small : hook.large;
  nibbleTime_ = roll(timing.nibble.min, timing.nibble.max);
  pullTime_ = timing.pull;
  power_ = fish.size + hook.powerBonus;
  powerMax_ = power_ + hook.powerMaxBonus;
  hookedEscaped_ = false;
  core::logDebug("[port:fishing] FISH_hookFish (fish.c:3115): kind {} size {} nibbles {} frames",
                 fish.kind, fish.size, nibbleTime_);
  hooked_ = fish;
}

void Fishing::hookedEscapes() {
  if (!hooked_) {
    return;
  }
  Fish& fish = *hooked_;
  hookedEscaped_ = true;
  bobberCommand(SinkCommand);
  fish.yaw = yawTowards(input_->player, fish.position);
  fish.state = FishState::Escaping;
  fish.framesOnState = -1;
}

void Fishing::hookedGrabbed() {
  if (!hooked_) {
    return;
  }
  hooked_->state = FishState::Struggling;
  hooked_->framesOnState = -1;
}

bool Fishing::tryStrike() {
  if (hooked_ && hooked_->state == FishState::Pulling && hooked_->framesOnState < pullTime_ / 2) {
    hookedGrabbed();
    return true;
  }
  hookedEscapes();
  return false;
}

void Fishing::steerHookedFromShore() {
  if (!hooked_) {
    return;
  }
  Fish& fish = *hooked_;
  for (int i = 0; i < ShoreTries; ++i) {
    if (onWater(bobber_.position + (forward(fish.yaw) * ShoreProbe))) {
      return;
    }
    if (const std::optional<glm::vec3> target = randomPointInSpot(fish.kind)) {
      fish.yaw = yawTowards(fish.position, *target);
    }
  }
}

void Fishing::approachBobber(Fish& fish) {
  const glm::vec3 offset = bobber_.position - fish.position;
  const float distance = glm::length(glm::vec2{offset.x, offset.z});
  if (distance >= MinNibbleDistance) {
    fish.yaw = yawTowards(fish.position, bobber_.position);
    fish.position += forward(fish.yaw) * std::clamp(distance, 1.0F, MaxNibbleStep);
  }
}

void Fishing::tickNibbling(Fish& fish) {
  if (fish.framesOnState == nibbleTime_) {
    bobberCommand(BiteCommand);
    baitEaten_ = true;
    emit(FishingEventKind::BaitEaten, bait_);
    fish.state = FishState::Pulling;
    fish.framesOnState = -1;
    return;
  }
  if (fish.size >= rules_.hook.largeSize) {
    if (roll(1, HintRoll) == 1) {
      bobberCommand(BigNibbleCommand);
    }
  } else if (roll(1, HintRoll) == 1 && nibbleTime_ - fish.framesOnState >= NibbleHint) {
    bobberCommand(NibbleCommand);
  }
  approachBobber(fish);
}

void Fishing::tickStruggling(Fish& fish) {
  if (roll(0, StruggleSoundRoll) == 0) {
    sound(rules_.sounds.struggle);
  }
  if (roll(1, TurnRoll) == 1) {
    fish.yaw = yawTowards(input_->player, fish.position) +
               fromOriginalAngle(roll(-StruggleTurn, StruggleTurn));
  }
  if (roll(1, SplashRoll) == 1) {
    spawnRipple(0, fish.position, FightScare, fish.size / 2, rippleScale(fish));
    spawnRipple(0, fish.position + (forward(fish.yaw) * static_cast<float>(fish.size)), FightScare,
                0, fish.size / 2);
  }
  steerHookedFromShore();
  const std::int32_t divisor = power_ <= powerMax_ / TiredShare ? TiredDivisor : FreshDivisor;
  // The original steps in whole units.
  const std::int32_t step = fish.speed / divisor;
  bobber_.position += forward(fish.yaw) * static_cast<float>(step);
  fish.position = bobber_.position;
  const bool check = pressedFrames_ == -1 ||
                     (pressedFrames_ >= LongHold && pressedFrames_ % LongHoldEvery == 0) ||
                     roll(1, RunRoll) < RunRollBelow;
  if (check && roll(1, PowerScale) <= (power_ * PowerScale) / powerMax_) {
    fish.yaw = yawTowards(input_->player, fish.position) +
               fromOriginalAngle(roll(-StruggleTurn, StruggleTurn));
    fish.speed = roll(RunSpeed.min, RunSpeed.max);
    nibbleTime_ = roll(RunTime.min, RunTime.max);
    fish.state = FishState::Running;
    fish.framesOnState = -1;
  } else if (state_ != RodState::Reeling) {
    hookedEscapes();
  }
}

void Fishing::tickRunning(Fish& fish) {
  if (fish.framesOnState % 2 == 0) {
    power_ = std::clamp(power_ - 1, 0, powerMax_);
  }
  if (roll(0, StruggleSoundRoll) == 0) {
    sound(rules_.sounds.run);
  }
  spawnRipple(0, fish.position, FightScare, 1, rippleScale(fish));
  steerHookedFromShore();
  bobber_.position += forward(fish.yaw) * static_cast<float>(fish.speed);
  fish.position = bobber_.position;
  if (state_ != RodState::Reeling) {
    hookedEscapes();
  } else if (fish.framesOnState >= nibbleTime_) {
    hookedGrabbed();
  }
}

void Fishing::tickLanding(Fish& fish) {
  const ReelStep step = reelStep(fish.position, input_->player);
  fish.yaw = step.yaw;
  fish.position = step.position;
  spawnRipple(0, fish.position, FightScare, 1, rippleScale(fish));
  if (roll(1, TurnRoll) < LandingSoundBelow) {
    sound(rules_.sounds.run);
  }
}

void Fishing::tickHooked() {
  if (!hooked_) {
    return;
  }
  Fish& fish = *hooked_;
  switch (fish.state) {
  case FishState::Nibbling:
    tickNibbling(fish);
    break;
  case FishState::Pulling:
    approachBobber(fish);
    if (fish.framesOnState >= pullTime_) {
      hookedEscapes();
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
      hooked_.reset();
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
