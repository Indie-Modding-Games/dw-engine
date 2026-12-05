#include <CoreOriginalMath.hpp>
#include <HitParticles.hpp>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <vector>

namespace dwe::game::battle {

namespace {

// libc rand(): 15 bits.
constexpr std::uint32_t RandMask = 0x7FFF;
constexpr std::size_t HitFlash = 2;
// The frames a spark runs before it may end, by `count` (fx->timer).
constexpr std::int32_t PlainTimer = 0x13;
constexpr std::int32_t HitTimer = 0x16;
constexpr std::int32_t BlockTimer = 0xE;
// createParticleFX: fx->endFrame = lifetime + 4.
constexpr std::int32_t EndFramePadding = 4;
// tickParticleFX: on its 10th and 13th frames a spark leaves particles on the fighter.
constexpr std::int32_t FirstBurst = 10;
constexpr std::int32_t SecondBurst = 13;
constexpr int FirstBurstParticles = 3;
constexpr std::int32_t ShortParticle = 0xE;
constexpr std::int32_t LongParticle = 0x16;
// tickParticleFX: a hit's spark puffs clouds over its last 4 frames, endFrame + 2 of them, each at
// a random angle and the fighter's radius plus up to half of it from its root node.
constexpr std::int32_t CloudFrames = 4;
constexpr std::int32_t CloudsOver = 2;
// tickCloudFX: a cloud is gone on its 14th frame.
constexpr std::int32_t CloudLife = 0xE;
// createCloudFX: at most 60 clouds (CLOUD_FX_DATA).
constexpr std::size_t CloudSlots = 0x3C;
// math.c _sin and _cos: 512 a turn; libgte's rsin and rcos 4096.
constexpr std::int32_t FixedShift = 12;

std::int32_t rand(ruleset::Random& random) {
  return static_cast<std::int32_t>(random.next() & RandMask);
}

std::int32_t sin512(std::int32_t angle) {
  return core::original::sin512(angle);
}
std::int32_t cos512(std::int32_t angle) {
  return core::original::cos512(angle);
}

using Cloud = HitParticles::Cloud;
using Spark = HitParticles::Spark;
using SparkFx = HitParticles::SparkFx;

// createCloudFX: at most 60.
void addCloud(std::vector<Cloud>& clouds, std::int32_t x, std::int32_t z) {
  if (clouds.size() >= CloudSlots) {
    return;
  }
  clouds.push_back({.x = x, .z = z, .state = 0});
}

// tickParticleFX on its 10th and 13th frames: the particles it leaves on the fighter. A plain
// spark leaves them only on a fighter; the battle's always have one.
void burst(ruleset::Random& random, const SparkFx& spark, FighterParticles& particles) {
  if (spark.state == FirstBurst) {
    const std::int32_t timer = spark.spark == Spark::Hit ? LongParticle : ShortParticle;
    if (spark.spark != Spark::Block) {
      for (int particle = 0; particle < FirstBurstParticles; ++particle) {
        particles.add(random, spark.fighter, timer);
      }
    }
    return;
  }
  if (spark.spark == Spark::Plain) {
    particles.add(random, spark.fighter, ShortParticle);
    particles.add(random, spark.fighter, ShortParticle);
  } else if (spark.spark == Spark::Hit) {
    particles.add(random, spark.fighter, LongParticle);
    particles.add(random, spark.fighter, ShortParticle);
  }
}

// A hit's clouds around the fighter's root node: where the fighter stands (the original's z is
// the world's negated).
void puff(ruleset::Random& random, const SparkFx& spark, std::span<const Fighter> fighters,
          std::vector<Cloud>& clouds) {
  const Fighter* fighter = spark.fighter < fighters.size() ? &fighters[spark.fighter] : nullptr;
  const std::int32_t baseX = fighter != nullptr ? fighter->position.x : 0;
  const std::int32_t baseZ = fighter != nullptr ? -fighter->position.z : 0;
  const std::int32_t radius = fighter != nullptr ? fighter->combatant.radius : 0;
  const std::int32_t spread = radius >> 1;
  for (std::int32_t i = 0; i < spark.endFrame + CloudsOver; ++i) {
    const std::int32_t angle = rand(random);
    const std::int32_t roll = rand(random);
    const std::int32_t distance = radius + (spread > 0 ? roll % spread : 0);
    addCloud(clouds, baseX + ((distance * sin512(angle)) >> FixedShift),
             baseZ - ((distance * cos512(angle)) >> FixedShift));
  }
}

// tickParticleFX.
void tickSpark(ruleset::Random& random, std::span<const Fighter> fighters,
               std::optional<SparkFx>& slot, FighterParticles& particles,
               std::vector<Cloud>& clouds) {
  SparkFx& spark = *slot;
  ++spark.state;
  --spark.endFrame;
  if (spark.state == FirstBurst || spark.state == SecondBurst) {
    burst(random, spark, particles);
    return;
  }
  if (spark.endFrame >= 0 && spark.endFrame < CloudFrames && spark.spark == Spark::Hit) {
    puff(random, spark, fighters, clouds);
    return;
  }
  if (spark.state >= spark.timer && spark.endFrame < 0) {
    slot.reset();
  }
}

} // namespace

void HitParticles::spawn(ruleset::Random& random, Spark spark, std::int32_t kind, Vec3 position,
                         FighterId fighter, std::int32_t lifetime) {
  const auto free = std::ranges::find_if(
      sparks_, [](const std::optional<SparkFx>& slot) { return !slot.has_value(); });
  if (free == sparks_.end()) {
    return;
  }
  SparkFx fx{.spark = spark, .kind = kind, .position = position, .fighter = fighter};
  const auto spread = [&random] {
    return (rand(random) % SparkRolls::SpreadRoll) - SparkRolls::SpreadHalf;
  };
  fx.spread[0][0] = spread();
  fx.spread[1][0] = spread();
  fx.spread[2][0] = spread();
  fx.spread[3][0] = (rand(random) % SparkRolls::FlashSizeRoll) + SparkRolls::FlashSizeFrom;
  fx.spread[0][1] = spread();
  fx.spread[1][1] = spread();
  fx.spread[2][1] = spread();
  fx.spread[3][1] = (rand(random) % SparkRolls::FlashSizeRoll) + SparkRolls::FlashSizeFrom;
  switch (spark) {
  case Spark::Plain:
    fx.timer = PlainTimer;
    break;
  case Spark::Hit:
    fx.timer = HitTimer;
    fx.spread[0][HitFlash] = spread();
    fx.spread[1][HitFlash] = spread();
    fx.spread[2][HitFlash] = spread();
    fx.spread[3][HitFlash] = (rand(random) % SparkRolls::HitSizeRoll) + SparkRolls::HitSizeFrom;
    break;
  case Spark::Block:
    fx.timer = BlockTimer;
    break;
  }
  if (kind < 0 || kind >= SparkKinds) {
    return;
  }
  fx.endFrame = lifetime + EndFramePadding;
  *free = fx;
}

void HitParticles::tick(ruleset::Random& random, std::span<const Fighter> fighters) {
  // The sparks were added to the world's objects
  // before the particles and clouds they leave, which then tick on the frame they appear
  // (measured: a hit on frame 87 left 3 particles on frame 96 that rolled their nodes on 98).
  for (std::optional<SparkFx>& slot : sparks_) {
    if (slot) {
      tickSpark(random, fighters, slot, particles_, clouds_);
    }
  }
  particles_.tick(random);
  for (Cloud& cloud : clouds_) {
    ++cloud.state;
  }
  std::erase_if(clouds_, [](const Cloud& cloud) { return cloud.state >= CloudLife; });
}

void HitParticles::attach(ruleset::Random& random, FighterId fighter, std::int32_t timer) {
  if (std::optional<FighterParticle>* added = particles_.add(random, fighter, timer)) {
    particles_.tick(random, *added);
  }
}

void HitParticles::clear() {
  sparks_.fill(std::nullopt);
  particles_.clear();
  clouds_.clear();
}

std::size_t HitParticles::sparks() const {
  return static_cast<std::size_t>(std::ranges::count_if(
      sparks_, [](const std::optional<SparkFx>& slot) { return slot.has_value(); }));
}

} // namespace dwe::game::battle
