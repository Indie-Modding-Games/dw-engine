#include "death/death/DeathShards.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <span>

#include "death/death/DeathGeometry.hpp"

namespace dwe::app {
namespace {

// dooa.c: DOOA_SHARD_WAVE_SCHEDULE: from frame 0x69 to 0x8C, PARTNER_WIREFRAME_TOTAL on each frame;
// each new value breaks a wave of faces.
constexpr std::int32_t WaveFrom = 0x69;
constexpr std::array<std::int8_t, 36> WaveSchedule{15, 15, 15, 15, 15, 14, 14, 14, 14, 13, 13, 13,
                                                   12, 12, 12, 11, 11, 11, 10, 10, 10, 9,  9,  8,
                                                   8,  7,  7,  6,  6,  5,  5,  4,  3,  2,  1,  0};
constexpr std::int32_t WaveUntil = 0x8D;
// DOOA_spawnShardWave: the bones from 2 break; DOOA_spawnBoneShards keeps a face of the wave when
// rand() & 3 is not 0.
constexpr std::uint32_t FirstShardBone = 2;
constexpr std::int32_t ShardKeepMask = 3;
// The partner is hidden at 0xD1 and the body is whole again.
constexpr std::int32_t BodyBackFrame = 0xD1;
constexpr std::int32_t FullShare = 16;
// Phase 3 starts: the shards flicker (DOOA_toggleShardFlicker).
constexpr std::int32_t FlickerFrame = 0x135;

// DOOA_updateShards: the flicker's colours, 60 plus up to 99; the shards' own shade 0x50.
constexpr std::int32_t ShardGreyMin = 60;
constexpr std::int32_t ShardGreyRoll = 100;
constexpr std::int32_t ShardShade = 0x50;
constexpr std::int32_t MaxFallSpeed = 0x400;
constexpr std::int32_t SpinRoll = 0x155;
constexpr std::int32_t SpinMin = 0xE3;
constexpr std::int32_t SpinCheck = 80;
constexpr std::int32_t SpinStep = 100;
constexpr std::int32_t RadiusNear = 0x64000;
constexpr std::int32_t RadiusFar = 0x190000;
constexpr std::int32_t DropRoll = 0x226;
constexpr std::int32_t RiseShift = 3;
constexpr std::int32_t ShrinkDelayRoll = 20;
constexpr std::int32_t ShrinkStep = 10;
constexpr std::int32_t EggCentreAbove = 100;

// DOOA_tickRebirth: the shards rise at 10 and close in at 100; they go at 132.
constexpr std::int32_t RiseFrame = 10;
constexpr std::int32_t CloseFrame = 100;
constexpr std::int32_t HatchFrame = 132;

// DOOA_spawnBoneShards for each bone from 2: of its object's faces, those of the wave (by their
// place among the object's) that rand() keeps.
void spawnWave(const EvolutionBody& body, std::int32_t wave, glm::ivec3 anchor,
               ruleset::Random& random, std::vector<DeathShard>& shards) {
  for (std::uint32_t bone = FirstShardBone; bone < body.boneCount(); ++bone) {
    for (const BodyFace& face : body.boneFaces(bone)) {
      const bool kept = (deathRoll(random) & ShardKeepMask) != 0;
      if (!kept || wireTableEntry(face.index) != wave) {
        continue;
      }
      DeathShard shard{.count = face.count, .uvs = face.uvs, .texture = face.texture};
      std::array<glm::ivec3, 4> corners{};
      glm::ivec3 sum{0};
      for (std::size_t i = 0; i < face.count; ++i) {
        corners.at(i) = toOriginalPoint(face.corners.at(i));
        sum += corners.at(i);
      }
      const glm::ivec3 centre = sum / static_cast<std::int32_t>(face.count);
      for (std::size_t i = 0; i < face.count; ++i) {
        shard.vertex.at(i) = corners.at(i) - centre;
      }
      shard.centre = centre - anchor;
      shard.radius = DeathOne;
      shard.axisDistance = static_cast<std::int32_t>(
          std::sqrt(static_cast<double>(shard.centre.x) * shard.centre.x +
                    static_cast<double>(shard.centre.z) * shard.centre.z));
      shard.axisDistance = std::max(shard.axisDistance, 1);
      shards.push_back(shard);
    }
  }
}

// They fall to the ground.
void fall(DeathShard& shard) {
  shard.fallSpeed = std::min(shard.fallSpeed + 1, MaxFallSpeed);
  shard.centre.y = std::min(shard.centre.y + shard.fallSpeed, 0);
}

// They rise in a widening spiral.
void rise(DeathShard& shard, bool entered, ruleset::Random& random) {
  if (entered) {
    shard.spin = 0;
    shard.spinMax = (deathRoll(random) % SpinRoll) + SpinMin;
    shard.radius = DeathOne;
    const std::int32_t near = RadiusNear / shard.axisDistance;
    const std::int32_t far = RadiusFar / shard.axisDistance;
    shard.targetRadius = far > near ? near + (deathRoll(random) % (far - near)) : near;
    shard.fallSpeed = 0;
    shard.dropDepth = deathRoll(random) % DropRoll;
  }
  shard.spin += shard.spinMax / SpinCheck == 0 ? 1 : shard.spinMax / SpinStep;
  shard.spin = std::min(shard.spin, shard.spinMax);
  shard.rotY += shard.spin;
  if (shard.radius < shard.targetRadius) {
    shard.radius += shard.targetRadius / SpinCheck == 0 ? 1 : shard.targetRadius / SpinStep;
  }
  shard.fallSpeed += 1;
  shard.centre.y = std::max(shard.centre.y - (shard.fallSpeed >> RiseShift), -shard.dropDepth);
}

void shrink(DeathShard& shard, std::int32_t anchorY) {
  shard.radius -= (shard.targetRadius / ShrinkStep) + 1;
  if (shard.radius < 0) {
    shard.radius = 0;
    shard.delay = -1;
  }
  shard.centre.y =
      originalLerp(-shard.dropDepth, anchorY - EggCentreAbove, shard.targetRadius, 0, shard.radius);
}

// They close in on the egg, each after a short wait.
void closeIn(DeathShard& shard, bool entered, std::int32_t anchorY, ruleset::Random& random) {
  if (entered) {
    shard.delay = deathRoll(random) % ShrinkDelayRoll;
    shard.targetRadius = shard.radius;
  }
  if (shard.delay > 0) {
    --shard.delay;
  } else {
    shrink(shard, anchorY);
  }
  shard.rotY = (shard.rotY + shard.spin) % DeathOne;
}

void tickShard(DeathShard& shard, std::int32_t state, bool entered, std::int32_t anchorY,
               ruleset::Random& random) {
  switch (state) {
  case 0:
    fall(shard);
    break;
  case 1:
    rise(shard, entered, random);
    break;
  case 2:
    shard.rotY += shard.spin;
    break;
  case 3:
    closeIn(shard, entered, anchorY, random);
    break;
  default:
    break;
  }
}

} // namespace

void DeathShards::clear() {
  bodyShare_ = FullShare;
  anchor_ = glm::ivec3{0};
  partnerHeight_ = 0.0F;
  shards_.clear();
  state_ = 0;
  prevState_ = 0;
  flicker_ = false;
  color_ = glm::ivec3{ShardShade};
}

void DeathShards::dissolve(std::int32_t frame, const EvolutionBody& body,
                           const DeathPartner& partner, ruleset::Random& random) {
  if (frame >= WaveFrom && frame < WaveUntil) {
    // Phase 2: the body turns to wireframe a sixteenth at a time, a wave of faces breaking off at
    // each step. The shards hang from where the partner stands (DOOA_storeDigimonY).
    const auto at = static_cast<std::size_t>(frame - WaveFrom);
    bodyShare_ = WaveSchedule.at(at);
    if (at == 0 || WaveSchedule.at(at - 1) != WaveSchedule.at(at)) {
      anchor_ = toOriginalPoint(partner.feet);
      partnerHeight_ = partner.height;
      spawnWave(body, bodyShare_, anchor_, random, shards_);
    }
  }
  if (frame == BodyBackFrame) {
    bodyShare_ = FullShare;
  }
  if (frame == FlickerFrame) {
    flicker_ = !flicker_;
  }
}

void DeathShards::rebirth(std::int32_t frame) {
  // DOOA_setShardState.
  if (frame == RiseFrame) {
    state_ = 1;
  }
  if (frame == CloseFrame) {
    state_ = 3;
  }
  if (frame == HatchFrame) {
    // DOOA_removeShardEffect.
    shards_.clear();
  }
}

void DeathShards::tick(ruleset::Random& random) {
  if (flicker_) {
    for (int channel = 0; channel < 3; ++channel) {
      color_[channel] = (deathRoll(random) % ShardGreyRoll) + ShardGreyMin;
    }
  }
  const bool entered = state_ != prevState_;
  for (DeathShard& shard : shards_) {
    tickShard(shard, state_, entered, anchor_.y, random);
  }
  prevState_ = state_;
}

void DeathShards::draw(const ScenePrimFrame& frame, std::optional<rhi::TextureId> glow,
                       std::vector<SortedPrim>& out) const {
  const glm::vec4 shardShade{glm::vec3{static_cast<float>(ShardShade) / DeathTexturedOne}, 1.0F};
  const glm::vec4 flickerShade{glm::vec3{color_} / DeathTexturedOne, 1.0F};
  // The flicker draws them in one colour (the glow page's white texel).
  const bool flat = flicker_ && glow.has_value();
  for (const DeathShard& shard : shards_) {
    if (shard.delay < 0) {
      continue;
    }
    const float angle =
        static_cast<float>(shard.rotY) * DeathTurnRadians / static_cast<float>(DeathOne);
    const float c = std::cos(angle);
    const float s = std::sin(angle);
    const glm::vec3 offset{static_cast<float>(shard.centre.x * shard.radius / DeathOne),
                           static_cast<float>(shard.centre.y),
                           static_cast<float>(shard.centre.z * shard.radius / DeathOne)};
    std::array<glm::vec3, 4> corners{};
    for (std::size_t i = 0; i < shard.count; ++i) {
      const glm::vec3 point = offset + glm::vec3{shard.vertex.at(i)};
      // RotMatrixY: x' = c x + s z, z' = -s x + c z.
      const glm::vec3 turned{(c * point.x) + (s * point.z), point.y,
                             (-s * point.x) + (c * point.z)};
      corners.at(i) = toWorldPoint(turned + glm::vec3{anchor_});
    }
    const std::array<glm::vec2, 4> white{};
    ScenePrim prim = facePrim(frame, shard.count, corners, flat ? white : shard.uvs,
                              flat ? *glow : shard.texture, flicker_ ? flickerShade : shardShade);
    out.push_back(SortedPrim{.depth = meanPointDepth(frame, std::span{corners.data(), shard.count}),
                             .prim = prim});
  }
}

} // namespace dwe::app
