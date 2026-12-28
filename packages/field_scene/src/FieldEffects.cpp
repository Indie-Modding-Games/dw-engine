#include <CoreOriginalMath.hpp>
#include <EvolutionEffects.hpp>
#include <FieldEffects.hpp>
#include <HitParticles.hpp>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <functional>
#include <utility>

namespace dwe::app {
namespace {

using Rolls = game::battle::SparkRolls;

// efe.c: createCloudFX: CLOUD_FX_DATA has 0x3C entries; tickCloudFX ends a cloud on its 14th frame.
constexpr std::size_t MaxClouds = 0x3C;

// efe.c: createParticleFX: PARTICLE_FX_DATA has 4 entries.
constexpr std::size_t FieldMaxSparks = 4;
// The frames the particles spread over, by `count` (fx->timer).
constexpr std::array<std::int32_t, 3> SparkTimers{0x13, 0x16, 0xE};
constexpr std::int32_t SparkEndExtra = 4;
// The colours by kind (fx->r, g, b).
constexpr std::array<glm::ivec3, 7> SparkColors{
    glm::ivec3{0xFF, 0x6E, 0x46}, glm::ivec3{0xFF, 0x6E, 0x46}, glm::ivec3{0xC8, 0xC8, 0x64},
    glm::ivec3{0xCC, 0x00, 0x88}, glm::ivec3{0x32, 0x32, 0xFF}, glm::ivec3{0x96, 0x96, 0x96},
    glm::ivec3{0xFF, 0x6E, 0x6E}};

// particle.c: tickHealingParticles: the effect lasts 44 frames; the spiral drops one particle a
// frame for 20 frames, a turn of 640 4096ths a frame, each lit for 17 frames and sized 15 to 84
// (rolled every frame); the ring drops four a frame for 39 frames, each lit for 5, on a circle
// 150 wider than the spiral, scattered by up to 30.
constexpr std::int32_t HealingFrames = 44;
constexpr std::int32_t SpiralFrames = 20;
constexpr std::int32_t SpiralTurn = 640;
constexpr std::int32_t TurnMask4096 = 0xFFF;
constexpr std::int32_t SpiralSizeRoll = 70;
constexpr std::int32_t SpiralSizeFrom = 15;
constexpr std::int32_t RingFrames = 39;
constexpr std::int32_t RingSlots = 5;
constexpr std::int32_t RingsPerFrame = 4;
constexpr std::int32_t RingWider = 150;
constexpr std::int32_t RingScatter = 60;
constexpr std::int32_t RingScatterHalf = 30;
constexpr std::int32_t RingTurn = 512;
constexpr std::int32_t RingTurnFrames = 13;
constexpr std::int32_t FieldFixedShift = 12;
// addHealingParticleEffect: the spiral starts 70 over the species' height, its radius 12 / 10 of
// the species'.
constexpr std::int32_t HealingLift = 70;
constexpr std::int32_t RadiusTimes = 12;
constexpr std::int32_t RadiusOver = 10;

// The original's rand(): 15 bits.
constexpr std::uint32_t RandMask = 0x7FFF;

// math.c _sin and _cos: 512 a turn.
using core::original::cos512;
using core::original::sin512;

// libc rand: 15 bits.
std::int32_t originalRand(ruleset::Random& random) {
  return static_cast<std::int32_t>(random.next() & RandMask);
}

void tickHealing(FieldHealing& healing, ruleset::Random& random) {
  ++healing.frame;
  if (healing.frame >= HealingFrames) {
    return;
  }
  const OriginalPoint& origin = healing.origin;
  if (healing.frame < SpiralFrames) {
    HealingMote& mote = healing.spiral.at(static_cast<std::size_t>(healing.frame));
    mote.counter = SpiralLit;
    // RotMatrixZYX(0, frame * 640, 0) applied to (radius, 0, 0).
    const std::int32_t turn = (healing.frame * SpiralTurn) & TurnMask4096;
    mote.position.x = ((healing.radius * core::original::rcos(turn)) >> FieldFixedShift) + origin.x;
    mote.position.z =
        (-(healing.radius * core::original::rsin(turn)) >> FieldFixedShift) + origin.z;
    mote.position.y = origin.y - originalLerp(0, origin.y, 0, SpiralFrames, healing.frame);
  }
  for (HealingMote& mote : healing.spiral) {
    --mote.counter;
    mote.size = (originalRand(random) % SpiralSizeRoll) + SpiralSizeFrom;
  }
  if (healing.frame < RingFrames) {
    for (std::int32_t i = 0; i < RingsPerFrame; ++i) {
      HealingMote& mote =
          healing.rings.at(static_cast<std::size_t>((healing.frame % RingSlots) + (i * RingSlots)));
      std::int32_t angle = originalLerp(0, RingTurn, 0, RingTurnFrames, healing.frame);
      // 512 / (i * 13 / 4): the first of the four divides by 0, which the console's divide
      // answers with -1.
      const std::int32_t step = (i * RingTurnFrames) / RingsPerFrame;
      angle += step != 0 ? RingTurn / step : -1;
      mote.counter = RingLit;
      const std::int32_t reach = healing.radius + RingWider;
      mote.position.x = origin.x + ((originalRand(random) % RingScatter) - RingScatterHalf) -
                        ((reach * sin512(angle)) >> FieldFixedShift);
      mote.position.z = origin.z + ((originalRand(random) % RingScatter) - RingScatterHalf) +
                        ((reach * cos512(angle)) >> FieldFixedShift);
      mote.position.y =
          originalLerp((originalRand(random) % RingScatter) - RingScatterHalf + origin.y, 0, 0,
                       RingFrames, healing.frame);
    }
  }
  for (HealingMote& mote : healing.rings) {
    --mote.counter;
  }
}

} // namespace

FieldEffects::FieldEffects(std::uint64_t seed) : random_(seed) {}

void FieldEffects::addCloud(std::int32_t x, std::int32_t z, FieldEffectBirth birth) {
  if (shown_.clouds.size() >= MaxClouds) {
    return;
  }
  // tickCloudFX the same frame when the maker is one of the objects.
  const std::int32_t state = birth == FieldEffectBirth::InObjects ? 1 : 0;
  shown_.clouds.push_back({.x = x, .z = z, .state = state, .born = state});
}

void FieldEffects::addDust(OriginalPoint at, float size, glm::vec3 tint) {
  if (shown_.clouds.size() < MaxClouds) {
    shown_.clouds.push_back(
        {.x = at.x, .z = at.z, .ground = at.y, .size = size, .tint = tint, .soft = true});
  }
}

std::optional<glm::ivec3> fieldSparkColor(std::int32_t kind) {
  if (kind < 0 || kind >= static_cast<std::int32_t>(SparkColors.size())) {
    return std::nullopt;
  }
  return SparkColors.at(static_cast<std::size_t>(kind));
}

void FieldEffects::addSpark(std::int32_t kind, std::int32_t mode, OriginalPoint position,
                            std::int32_t lifetime, FieldEffectBirth birth) {
  if (shown_.sparks.size() >= FieldMaxSparks) {
    return;
  }
  FieldSpark spark{.position = position, .mode = mode};
  const auto spread = [&] {
    return (originalRand(random_) % Rolls::SpreadRoll) - Rolls::SpreadHalf;
  };
  for (std::size_t flash = 0; flash < 2; ++flash) {
    spark.spread[0][flash] = spread();
    spark.spread[1][flash] = spread();
    spark.spread[2][flash] = spread();
    spark.spread[3][flash] = (originalRand(random_) % Rolls::FlashSizeRoll) + Rolls::FlashSizeFrom;
  }
  if (mode < 0 || mode >= static_cast<std::int32_t>(SparkTimers.size())) {
    return;
  }
  spark.timer = SparkTimers.at(static_cast<std::size_t>(mode));
  if (mode == 1) {
    spark.spread[0][2] = spread();
    spark.spread[1][2] = spread();
    spark.spread[2][2] = spread();
    spark.spread[3][2] = (originalRand(random_) % Rolls::HitSizeRoll) + Rolls::HitSizeFrom;
  }
  const std::optional<glm::ivec3> color = fieldSparkColor(kind);
  if (!color) {
    return;
  }
  spark.color = *color;
  spark.endFrame = lifetime + SparkEndExtra;
  if (birth == FieldEffectBirth::InObjects) {
    // tickParticleFX the same frame.
    ++spark.state;
    --spark.endFrame;
  }
  spark.born = spark.state;
  shown_.sparks.push_back(spark);
}

bool FieldEffects::addHealing(OriginalPoint feet, std::int32_t height, std::int32_t radius,
                              bool ring) {
  if (shown_.healing) {
    return false;
  }
  FieldHealing healing{.frame = 0,
                       .origin = {feet.x, -height - HealingLift, feet.z},
                       .radius = (radius * RadiusTimes) / RadiusOver,
                       .ring = ring};
  shown_.healing = healing;
  return true;
}

void FieldEffects::setButterfly() {
  if (!shown_.butterfly) {
    shown_.butterfly = FieldButterfly{};
  }
}

void FieldEffects::clear() {
  shown_.clouds.clear();
  shown_.sparks.clear();
  shown_.healing.reset();
  shown_.butterfly.reset();
  shown_.glows.clear();
  pending_ = 0.0;
}

void FieldEffects::advance(double seconds, double frameSeconds, bool inMenu) {
  if (frameSeconds <= 0.0) {
    return;
  }
  if (empty()) {
    pending_ = 0.0;
    return;
  }
  pending_ += seconds;
  while (pending_ >= frameSeconds) {
    pending_ -= frameSeconds;
    tickFrame(inMenu);
  }
}

float FieldEffects::progress(double ahead, double frameSeconds) const {
  if (frameSeconds <= 0.0) {
    return 1.0F;
  }
  return static_cast<float>(std::clamp((pending_ + ahead) / frameSeconds, 0.0, 1.0));
}

void FieldEffects::tickFrame(bool inMenu) {
  // tickCloudFX.
  for (FieldCloud& cloud : shown_.clouds) {
    ++cloud.state;
  }
  std::erase_if(shown_.clouds, [](const FieldCloud& cloud) { return cloud.state >= CloudFrames; });
  // tickParticleFX: without a fighter, the sparks only count their frames.
  for (FieldSpark& spark : shown_.sparks) {
    ++spark.state;
    --spark.endFrame;
  }
  std::erase_if(shown_.sparks, [](const FieldSpark& spark) {
    return spark.state >= spark.timer && spark.endFrame < 0;
  });
  if (shown_.healing) {
    tickHealing(*shown_.healing, random_);
    if (shown_.healing->frame >= HealingFrames) {
      shown_.healing.reset();
    }
  }
  // tickButterfly.
  if (shown_.butterfly) {
    shown_.butterfly->moved = !inMenu;
    if (!inMenu) {
      ++shown_.butterfly->frame;
    }
  }
}

namespace {

// createNinjamonEffect: randomLimit(10) + 12 across, + 3 down a frame.
constexpr std::int32_t SmokeStepX = 12;
constexpr std::int32_t SmokeStepY = 3;
// renderNinjamonEffect: past x 0xA0 an object starts over; 0x3C frames.
constexpr std::int32_t SmokeEdge = 0xA0;
constexpr std::int32_t SmokeFrames = 0x3C;

} // namespace

void ObjectSmoke::start(std::span<const glm::ivec2> places) {
  counter_ = 0;
  stored_.fill(glm::ivec2{0});
  std::ranges::copy(places.first(std::min(places.size(), Objects)), stored_.begin());
  for (glm::ivec2& step : steps_) {
    step.x = roll(SmokeStepX);
    step.y = roll(SmokeStepY);
  }
  active_ = true;
}

bool ObjectSmoke::frame(std::span<glm::ivec2> places) {
  if (!active_) {
    return false;
  }
  const std::size_t count = std::min(places.size(), Objects);
  for (std::size_t i = 0; i < count; ++i) {
    places[i] += steps_.at(i);
    if (places[i].x > SmokeEdge) {
      places[i] = stored_.at(i);
      steps_.at(i) = {roll(SmokeStepX), roll(SmokeStepY)};
    }
  }
  ++counter_;
  if (counter_ >= SmokeFrames) {
    active_ = false;
    return true;
  }
  return false;
}

} // namespace dwe::app
