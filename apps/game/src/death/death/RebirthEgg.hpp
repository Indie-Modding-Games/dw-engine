#pragma once

#include <dwe/ruleset/random.hpp>

#include <glm/glm.hpp>

#include <array>
#include <cstdint>
#include <optional>
#include <utility>
#include <vector>

#include "body_face.hpp"
#include "evolution/scene/EvolutionEffects.hpp"
#include "scene_prims.hpp"

namespace dwe::app {

// A face of a broken egg piece (doo2.c: Doo2Shard) in the original's axes: it flies along its
// normal and falls until it lies on the ground.
struct EggShard {
  BodyFace face;
  // The mean of its first three normals, 4096 long.
  glm::ivec3 centre{0};
  glm::ivec3 offset{0};
  std::int32_t frame = 0;
};

// The faces of one broken egg piece (doo2.c: DOO2_buildShardSet).
struct EggShardSet {
  std::vector<EggShard> shards;
  std::int32_t timer = 0;
};

// The rebirth's egg (dooa.c: DOOA_renderRebirth, doo2.c): it fills in from wireframe, throws
// sparks while it opens and breaks in pieces around the new baby.
class RebirthEgg {
public:
  void clear();

  // DOOA_tickRebirth on this frame of the rebirth: the egg of TAMA.TMD's `slot` shows, fills in,
  // throws its sparks and breaks.
  void step(std::int32_t frame, std::int32_t slot, const std::vector<std::vector<BodyFace>>* egg);
  // DOO2_tickShardSet and the broken pieces' faces moving.
  void tick();

  // The egg's whole pieces, wireframe until it fills in, a rolled grey each.
  void drawPieces(const ScenePrimFrame& frame, rhi::TextureId white, ruleset::Random& random,
                  std::vector<SortedPrim>& out) const;
  // DOO2_renderShardSet: the broken pieces' faces, darkening.
  void drawShards(const ScenePrimFrame& frame, std::vector<SortedPrim>& out) const;
  // DOO2_renderSparkStreak: rays from over the partner.
  void drawStreaks(const ScenePrimFrame& frame, rhi::TextureId spark, ruleset::Random& random,
                   std::vector<SortedPrim>& out) const;

  // Egg pieces broken since the last call: each plays the sparkle sound.
  [[nodiscard]] std::int32_t takePieceBreaks() { return std::exchange(pieceBreaks_, 0); }
  [[nodiscard]] std::int32_t share() const { return share_; }
  [[nodiscard]] bool shown() const { return slot_.has_value(); }
  [[nodiscard]] const std::vector<EggShardSet>& shards() const { return shards_; }
  [[nodiscard]] std::int32_t streaks() const { return streaks_; }

private:
  void breakPiece(std::int32_t piece);

  std::optional<std::int32_t> slot_;
  const std::vector<std::vector<BodyFace>>* egg_ = nullptr;
  std::int32_t share_ = 0;
  std::array<bool, 6> pieceGone_{};
  std::vector<EggShardSet> shards_;
  std::int32_t pieceBreaks_ = 0;
  std::int32_t streaks_ = 0;
};

} // namespace dwe::app
