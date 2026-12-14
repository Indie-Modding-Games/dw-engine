#include <StatusAuras.hpp>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <optional>

#include "mechanics/effects/effect_math.hpp"

namespace dwe::game::battle {

namespace {

namespace math = effect_math;

using status_pools::ItemParticleCount;

constexpr std::uint32_t RandMask = 0x7FFF;
constexpr std::int32_t One = 4096;

// BTL_initializeItemParticleVelocities: each glow leaves straight up at 0x230 / 16 tilted by up to
// 500 either way about x and turned at random about y; the drag takes x and z back over 60 to 30
// frames, the more tilted the sooner.
constexpr std::int32_t ItemSpeed = 0x230;
constexpr std::int32_t ItemTiltRange = 1000;
constexpr std::int32_t ItemTiltHalf = 0x1F4;
constexpr std::int32_t ItemDragSlow = 0x3C;
constexpr std::int32_t ItemDragFast = 0x1E;
constexpr std::int32_t ItemTiltMost = 0x226;
// BTL_addItemParticles, BTL_tickItemParticles: the burst lasts 0x28 frames, each glow 0x19,
// gravity 0x36, from 0xFF0 of brightness down to 0.
constexpr std::int32_t ItemBurstFrames = 0x28;
constexpr std::int32_t ItemLife = 0x19;
constexpr std::int32_t ItemGravity = 0x36;
constexpr std::int32_t ItemBrightness = 0xFF0;
constexpr std::int32_t SubUnitShift = 4;

// BTL_initializeUnk2, BTL_initializeFinisherAuraModel: a spark's corners 30-59 (50-99 for the
// rings) to either side and 800-1199 out, turned at random.
constexpr std::int32_t FinisherSparkWidth = 30;
constexpr std::int32_t RingSparkWidth = 0x32;
constexpr std::int32_t SparkReach = 0x320;
constexpr std::int32_t SparkReachRange = 0x190;
constexpr std::int32_t HalfCircle = 180;
constexpr std::int32_t FullCircle = 360;

std::int32_t rand15(ruleset::Random& random) {
  return static_cast<std::int32_t>(random.next() & RandMask);
}

StatusVec3 vec3Of(const math::Vector& v) {
  return {v.x, v.y, v.z};
}

// The two corners of a spark: (width, 0, reach) and (-width, 0, reach) turned by `rotation`.
StatusSparkPair sparkOf(std::int32_t width, std::int32_t reach, const math::Vector& rotation) {
  const math::Matrix m = math::rotZYX(rotation);
  return {.first = vec3Of(math::toShort(math::apply(m, {.x = width, .y = 0, .z = reach}))),
          .second = vec3Of(math::toShort(math::apply(m, {.x = -width, .y = 0, .z = reach})))};
}

void tickBurst(StatusAuras::ItemBurst& burst,
               const std::array<std::array<std::int32_t, 2>, ItemParticleCount>& drag) {
  for (std::size_t i = 0; i < ItemParticleCount; ++i) {
    StatusAuras::ItemParticle& particle = burst.particles.at(i);
    --particle.life;
    particle.velocity[0] -= drag.at(i)[0];
    particle.velocity[1] += ItemGravity;
    particle.velocity[2] -= drag.at(i)[1];
    for (std::size_t axis = 0; axis < 3; ++axis) {
      particle.position.at(axis) += particle.velocity.at(axis);
    }
    particle.brightness -= ItemBrightness / ItemLife;
  }
}

} // namespace

void StatusAuras::rollItems(ruleset::Random& random) {
  for (std::size_t i = 0; i < ItemParticleCount; ++i) {
    const std::int32_t tilt = (rand15(random) % ItemTiltRange) - ItemTiltHalf;
    const std::int32_t turn = rand15(random) % One;
    const math::Matrix m = math::rotZYX({.x = tilt, .y = turn, .z = 0});
    const math::Vector out = math::toShort(math::apply(m, {.x = 0, .y = -ItemSpeed, .z = 0}));
    itemVelocities_.at(i) = vec3Of(out);
    const std::int32_t frames =
        math::lerp(ItemDragSlow, ItemDragFast, 0, ItemTiltMost, std::abs(tilt));
    itemDrag_.at(i) = {out.x / frames, out.z / frames};
  }
}

void StatusAuras::rollSparks(ruleset::Random& random) {
  for (StatusSparkPair& spark : ringSparks_) {
    const std::int32_t width = (rand15(random) % RingSparkWidth) + RingSparkWidth;
    const std::int32_t reach = (rand15(random) % SparkReachRange) + SparkReach;
    const std::int32_t x = rand15(random);
    const std::int32_t y = rand15(random);
    const std::int32_t z = rand15(random);
    spark = sparkOf(width, reach, {.x = x, .y = y, .z = z});
  }
  for (StatusSparkPair& spark : finisherSparks_) {
    const std::int32_t width = (rand15(random) % FinisherSparkWidth) + FinisherSparkWidth;
    const std::int32_t reach = (rand15(random) % SparkReachRange) + SparkReach;
    const std::int32_t x = (rand15(random) % One) * HalfCircle / FullCircle;
    const std::int32_t y = rand15(random);
    spark = sparkOf(width, reach, {.x = x, .y = y, .z = 0});
  }
}

std::optional<std::size_t> StatusAuras::addFinisherAura(FighterId fighter, std::int32_t duration,
                                                        AuraTint tint) {
  for (std::size_t slot = 0; slot < finisherAuras_.size(); ++slot) {
    if (!finisherAuras_.at(slot)) {
      finisherAuras_.at(slot) = FinisherAura{
          .fighter = fighter, .frame = 0, .duration = duration, .spin = 0, .tint = tint};
      return slot;
    }
  }
  return std::nullopt;
}

void StatusAuras::removeFinisherAura(std::size_t slot) {
  if (slot < finisherAuras_.size()) {
    finisherAuras_.at(slot).reset();
  }
}

void StatusAuras::addItemParticles(FighterId fighter, const Fighter& body) {
  const auto free = std::ranges::find_if(
      itemBursts_, [](const std::optional<ItemBurst>& slot) { return !slot.has_value(); });
  if (free == itemBursts_.end()) {
    return;
  }
  ItemBurst burst{
      .fighter = fighter, .origin = body.position, .timer = ItemBurstFrames, .particles = {}};
  for (std::size_t i = 0; i < ItemParticleCount; ++i) {
    burst.particles.at(i) = ItemParticle{.life = ItemLife,
                                         .position = {0, -body.combatant.height << SubUnitShift, 0},
                                         .velocity = itemVelocities_.at(i),
                                         .brightness = ItemBrightness};
  }
  *free = burst;
}

void StatusAuras::tick(ruleset::Random& random) {
  for (std::optional<FinisherAura>& aura : finisherAuras_) {
    if (!aura) {
      continue;
    }
    if (++aura->frame > aura->duration) {
      aura.reset();
      continue;
    }
    aura->spin = rand15(random);
  }
  for (std::optional<ItemBurst>& burst : itemBursts_) {
    if (!burst) {
      continue;
    }
    if (--burst->timer < 0) {
      burst.reset();
      continue;
    }
    tickBurst(*burst, itemDrag_);
  }
}

void StatusAuras::clear() {
  finisherAuras_.fill(std::nullopt);
  itemBursts_.fill(std::nullopt);
}

} // namespace dwe::game::battle
