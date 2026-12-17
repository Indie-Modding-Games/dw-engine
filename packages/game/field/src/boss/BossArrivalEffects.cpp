#include <BossArrivalEffects.hpp>
#include <CoreOriginalMath.hpp>

#include <algorithm>

namespace dwe::game::field {

namespace {

constexpr std::int32_t EffectsOne = 4096;
constexpr std::int32_t EffectsQuarterTurn512 = 0x80;
// EAB_tickBuildupRing and EAB_tickSpawnRing: the frames a ring lives.
constexpr std::int32_t BuildupRingLife = 0x12;
constexpr std::int32_t SpawnRingLife = 9;
// EAB_renderBuildupRing and EAB_renderSpawnRing: both grow over 18 frames.
constexpr std::int32_t RingGrowth = 0x12;
// EAB_tickParticle: a particle lives until its timer reaches 0x56.
constexpr std::int32_t ParticleLife = 0x56;
// EAB_renderParticle: half the square's side grows from 8 to 0x9c4.
constexpr std::int32_t ParticleHalfFrom = 8;
constexpr std::int32_t ParticleHalfTo = 0x9c4;
// MAIN_D_80134C3C: the particles' colour, its green replaced.
constexpr std::array<std::int32_t, 3> ParticleBase{0x0a, 0xff, 0x0a};
// EAB_D_8006170C: where EAB_tick's nine flashes glow (x, y, z in the original's axes) and the
// scale each grows to (the vector's fourth word).
struct FlashPlace {
  std::int32_t x = 0;
  std::int32_t y = 0;
  std::int32_t z = 0;
  std::int32_t scaleTo = 0;
};
constexpr std::array<FlashPlace, 9> FlashPlaces{{{0, -300, -900, 5120},
                                                 {500, -300, -2100, 5120},
                                                 {1000, -300, -1500, 5120},
                                                 {600, -300, -700, 5120},
                                                 {-800, -300, 500, 5120},
                                                 {900, -300, -100, 5120},
                                                 {-200, -300, -2800, 5120},
                                                 {-1200, -300, 100, 5120},
                                                 {-1200, -300, -2500, 5120}}};
} // namespace

std::int32_t effectLerp(std::int32_t start, std::int32_t end, std::int32_t t0, std::int32_t t1,
                        std::int32_t t) {
  return core::original::lerp(start, end, t0, t1, t);
}

std::int32_t sin512(std::int32_t angle) {
  return core::original::sin512(angle);
}

BossRingScale bossRingScale(const BossRing& ring) {
  const std::int32_t rise = sin512(effectLerp(0, EffectsQuarterTurn512, 1, RingGrowth, ring.timer));
  if (ring.kind == BossRingKind::Buildup) {
    // EAB_renderBuildupRing: narrows from 0x10b8 to 0x614 while it rises to 0xd98.
    return {.across = effectLerp(0x10b8, 0x614, 1, RingGrowth, ring.timer),
            .high = ((rise * 0xc3c) / EffectsOne) + 0x15c};
  }
  // EAB_renderSpawnRing: narrows from 0x16cc toward 0x10b8 while it rises toward 0x366.
  return {.across = effectLerp(0x16cc, 0x10b8, 1, RingGrowth, ring.timer),
          .high = ((rise * 0x2b8) / EffectsOne) + 0xae};
}

std::int32_t bossParticleHalfSide(const BossParticle& particle) {
  return effectLerp(ParticleHalfFrom, ParticleHalfTo, 0, ParticleLife, particle.timer);
}

std::array<std::int32_t, 3> bossParticleColour(const BossParticle& particle) {
  std::array<std::int32_t, 3> colour{};
  for (std::size_t i = 0; i < colour.size(); ++i) {
    colour.at(i) = effectLerp(particle.rgb.at(i), 0, 0, ParticleLife, particle.timer);
  }
  return colour;
}

void BossArrivalEffects::addRing(BossRingKind kind) {
  for (std::optional<BossRing>& slot : rings_) {
    if (!slot) {
      slot = BossRing{.kind = kind, .timer = 0};
      return;
    }
  }
}

BossParticle& BossArrivalEffects::addParticle(glm::vec3 point) {
  if (particles_.size() < BossParticleSlots) {
    particles_.push_back({.point = point, .rgb = ParticleBase, .timer = 0});
  }
  return particles_.back();
}

void BossArrivalEffects::startFlashes() {
  flashes_.clear();
  for (const FlashPlace& place : FlashPlaces) {
    flashes_.push_back(
        {.point = {place.x, place.y, place.z}, .scaleTo = place.scaleTo, .progress = 0});
  }
}

void BossArrivalEffects::tick() {
  for (std::optional<BossRing>& slot : rings_) {
    if (!slot) {
      continue;
    }
    ++slot->timer;
    const std::int32_t life = slot->kind == BossRingKind::Buildup ? BuildupRingLife : SpawnRingLife;
    if (slot->timer >= life) {
      slot.reset();
    }
  }

  // EAB_tickParticle: one at 0x56 goes, the others count on.
  std::erase_if(particles_,
                [](const BossParticle& particle) { return particle.timer >= ParticleLife; });
  for (BossParticle& particle : particles_) {
    ++particle.timer;
  }

  // efe.c: tickEFEFlash: one more frame; at its last it goes.
  for (BossFlash& flash : flashes_) {
    ++flash.progress;
  }
  std::erase_if(flashes_, [](const BossFlash& flash) { return flash.progress >= BossFlashFrames; });
}

} // namespace dwe::game::field
