#include "death/death/RebirthEgg.hpp"

#include <dwe/core/math.hpp>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <span>

#include "death/death/DeathGeometry.hpp"
#include "evolution/scene/EvolutionPrims.hpp"

namespace dwe::app {
namespace {

// DOOA_tickRebirth: the egg fills in from 100 to 132 (16 from 130); sparks until 147, fading by
// 150; the egg breaks from frame 203, a piece on the entries of DOOA_SPARKLE_BONE_IDS that are not
// negative.
constexpr std::int32_t EggFillFrom = 100;
constexpr std::int32_t EggFillTo = 132;
constexpr std::int32_t EggFullFrom = 130;
constexpr std::int32_t HatchFrame = 132;
constexpr std::int32_t SwapFrame = 152;
constexpr std::int32_t StreaksUntil = 147;
constexpr std::int32_t StreaksFrom = 5;
constexpr std::int32_t StreaksFadeTo = 150;
constexpr std::int32_t BreakFrom = 203;
// The piece that breaks on each frame of the table (frames 4, 14, 24, 34, 44 and 45); -1 none.
constexpr std::array<std::int8_t, 47> PieceTable = [] {
  std::array<std::int8_t, 47> table{};
  table.fill(-1);
  constexpr std::array<std::size_t, 6> BreakFrames{4, 14, 24, 34, 44, 45};
  for (std::size_t piece = 0; piece < BreakFrames.size(); ++piece) {
    table.at(BreakFrames.at(piece)) = static_cast<std::int8_t>(piece);
  }
  return table;
}();
constexpr std::int32_t PiecesPerEgg = 6;
constexpr std::int32_t FullShare = 16;

// doo2.c: a broken piece lives 41 frames, its shade from 128 down to 54; its faces move by their
// normal over 240 (speed 80 times 3) and fall faster each frame; at most 6 pieces.
constexpr std::int32_t PieceLife = 41;
constexpr std::int32_t PieceShadeSpan = 74;
constexpr std::int32_t PieceShadeSteps = 40;
constexpr std::int32_t PieceShadeMin = 54;
constexpr std::int32_t PieceSpeed = 80 * 3;
constexpr std::size_t MaxPieces = 6;

// DOO2_renderSparkStreak: from 100 over the partner, a ray of 400 to 500 tilted up by rand() %
// customRandom(-170, 1024), its side corner up to 50 off each way, grey 10 to 137, from DEFEFF
// (palette 1) at (95, 32), (95, 39), (48, 32), added.
constexpr std::int32_t StreakAbove = 100;
constexpr std::int32_t StreakTiltFrom = -170;
constexpr std::int32_t StreakTiltTo = 1024;
constexpr std::int32_t StreakFrom = 400;
constexpr std::int32_t StreakTo = 500;
constexpr std::int32_t StreakJitter = 50;
constexpr std::int32_t StreakGreyRoll = 128;
constexpr std::int32_t StreakGreyMin = 10;

void moveShard(EggShard& shard) {
  const std::array<glm::ivec3, 4> corners{
      toOriginalPoint(shard.face.corners[0]), toOriginalPoint(shard.face.corners[1]),
      toOriginalPoint(shard.face.corners[2]), toOriginalPoint(shard.face.corners[3])};
  // doo2.c reads the third corner's z where it means its y.
  std::int32_t height = corners[0].y + corners[1].y + corners[2].z;
  if (shard.face.count == 4) {
    height += corners[3].y;
  }
  height /= static_cast<std::int32_t>(shard.face.count);
  shard.frame += 1;
  shard.offset.y += shard.frame + (shard.centre.y / PieceSpeed);
  if (shard.offset.y + height > 0) {
    shard.offset.y = -height;
  } else {
    shard.offset.x += shard.centre.x / PieceSpeed;
    shard.offset.z += shard.centre.z / PieceSpeed;
  }
}

SortedPrim streakPrim(const ScenePrimFrame& frame, rhi::TextureId spark, ruleset::Random& random) {
  const glm::vec3 origin{0.0F, static_cast<float>(-StreakAbove), 0.0F};
  const auto between = [&](std::int32_t from, std::int32_t to) {
    return from + (deathRoll(random) % (to - from + 1));
  };
  const std::int32_t tilt = between(StreakTiltFrom, StreakTiltTo);
  const auto pitch = static_cast<float>(tilt != 0 ? deathRoll(random) % tilt : 0);
  const auto yaw = static_cast<float>(deathRoll(random));
  const auto length = static_cast<float>(between(StreakFrom, StreakTo));
  // RotMatrixZYX with no roll on (0, 0, length).
  const float rx = pitch * DeathTurnRadians / static_cast<float>(DeathOne);
  const float ry = yaw * DeathTurnRadians / static_cast<float>(DeathOne);
  const glm::vec3 tip =
      origin + glm::vec3{std::sin(ry) * length, -std::sin(rx) * std::cos(ry) * length,
                         std::cos(rx) * std::cos(ry) * length};
  const auto jitterX = static_cast<float>(between(-StreakJitter, StreakJitter));
  const auto jitterY = static_cast<float>(between(-StreakJitter, StreakJitter));
  const auto jitterZ = static_cast<float>(between(-StreakJitter, StreakJitter));
  const glm::vec3 side = tip + glm::vec3{jitterX, jitterY, jitterZ};
  const float grey =
      static_cast<float>((deathRoll(random) % StreakGreyRoll) + StreakGreyMin) / DeathTexturedOne;
  const std::array<glm::vec3, 3> points{toWorldPoint(side), toWorldPoint(origin),
                                        toWorldPoint(tip)};
  ScenePrim ray{.shape = ScenePrim::Shape::Triangle,
                .color = glm::vec4{glm::vec3{grey}, 1.0F},
                .texture = spark,
                .blend = ScenePrimBlend::Additive};
  for (std::size_t corner = 0; corner < points.size(); ++corner) {
    ray.corners.at(corner) = {.clip = frame.clip(points.at(corner)),
                              .uv = SparkStreakTexels.at(corner) / SparkStreakImageSize};
  }
  return SortedPrim{.depth = meanPointDepth(frame, points), .prim = ray};
}

} // namespace

void RebirthEgg::clear() {
  slot_.reset();
  egg_ = nullptr;
  share_ = 0;
  pieceGone_.fill(false);
  shards_.clear();
  pieceBreaks_ = 0;
  streaks_ = 0;
}

void RebirthEgg::step(std::int32_t frame, std::int32_t slot,
                      const std::vector<std::vector<BodyFace>>* egg) {
  if (frame == 1) {
    // DOOA_getSequenceState: the egg shows as wireframe, whole.
    slot_ = slot;
    egg_ = egg;
    share_ = 0;
    pieceGone_.fill(false);
  }
  streaks_ = 0;
  if (frame > EggFillFrom && frame <= EggFillTo) {
    share_ = frame >= EggFullFrom ? FullShare
                                  : originalLerp(1, FullShare, EggFillFrom, EggFillTo, frame);
  }
  if (frame == HatchFrame) {
    // DOO2_releaseAllShardSets.
    shards_.clear();
  }
  if (frame > HatchFrame && frame <= SwapFrame && frame < StreaksUntil) {
    // Phase 0xCE: sparks while the egg is opening.
    streaks_ = originalLerp(StreaksFrom, 0, HatchFrame, StreaksFadeTo, frame);
  }
  if (frame >= BreakFrom && frame - BreakFrom < static_cast<std::int32_t>(PieceTable.size())) {
    // Phase 0xD0: the egg breaks around the baby.
    const std::int32_t piece = PieceTable.at(static_cast<std::size_t>(frame - BreakFrom));
    if (piece >= 0) {
      breakPiece(piece);
    }
  }
}

void RebirthEgg::breakPiece(std::int32_t piece) {
  // DOO2_buildShardSet: the piece's faces fly apart; the egg no longer draws it.
  pieceGone_.at(static_cast<std::size_t>(piece)) = true;
  pieceBreaks_ += 1;
  if (egg_ == nullptr || !slot_ || shards_.size() >= MaxPieces) {
    return;
  }
  const auto object = static_cast<std::size_t>((*slot_ * PiecesPerEgg) + piece);
  if (object >= egg_->size()) {
    return;
  }
  EggShardSet set;
  for (const BodyFace& face : egg_->at(object)) {
    const glm::vec3 normal = core::fromOriginalAxes(face.normal) * static_cast<float>(DeathOne);
    set.shards.push_back({.face = face,
                          .centre = glm::ivec3{static_cast<std::int32_t>(normal.x),
                                               static_cast<std::int32_t>(normal.y),
                                               static_cast<std::int32_t>(normal.z)}});
  }
  shards_.push_back(std::move(set));
}

void RebirthEgg::tick() {
  // DOO2_tickShardSet (DOO2_releaseShardSet once its time is over), then DOO2_renderTriShard and
  // DOO2_renderQuadShard move the faces.
  std::erase_if(shards_, [](EggShardSet& set) { return ++set.timer >= PieceLife; });
  for (EggShardSet& set : shards_) {
    for (EggShard& shard : set.shards) {
      moveShard(shard);
    }
  }
}

void RebirthEgg::drawPieces(const ScenePrimFrame& frame, rhi::TextureId white,
                            ruleset::Random& random, std::vector<SortedPrim>& out) const {
  if (!slot_ || egg_ == nullptr) {
    return;
  }
  for (std::size_t piece = 0; piece < pieceGone_.size(); ++piece) {
    const auto object = static_cast<std::size_t>(*slot_ * PiecesPerEgg) + piece;
    if (pieceGone_.at(piece) || object >= egg_->size()) {
      continue;
    }
    const std::int32_t grey = WireGreyMin + (deathRoll(random) % (WireGreyMax - WireGreyMin));
    addWiredFaces(egg_->at(object), {.share = share_, .grey = grey, .shade = {}}, frame, white,
                  out);
  }
}

void RebirthEgg::drawShards(const ScenePrimFrame& frame, std::vector<SortedPrim>& out) const {
  for (const EggShardSet& set : shards_) {
    const float shade =
        static_cast<float>((((PieceLife - set.timer) * PieceShadeSpan) / PieceShadeSteps) +
                           PieceShadeMin) /
        DeathTexturedOne;
    for (const EggShard& shard : set.shards) {
      std::array<glm::vec3, 4> corners{};
      for (std::size_t i = 0; i < shard.face.count; ++i) {
        corners.at(i) =
            toWorldPoint(glm::vec3{toOriginalPoint(shard.face.corners.at(i)) + shard.offset});
      }
      out.push_back(
          SortedPrim{.depth = meanPointDepth(frame, std::span{corners.data(), shard.face.count}),
                     .prim = facePrim(frame, shard.face.count, corners, shard.face.uvs,
                                      shard.face.texture, glm::vec4{glm::vec3{shade}, 1.0F})});
    }
  }
}

void RebirthEgg::drawStreaks(const ScenePrimFrame& frame, rhi::TextureId spark,
                             ruleset::Random& random, std::vector<SortedPrim>& out) const {
  for (std::int32_t i = 0; i < streaks_; ++i) {
    out.push_back(streakPrim(frame, spark, random));
  }
}

} // namespace dwe::app
