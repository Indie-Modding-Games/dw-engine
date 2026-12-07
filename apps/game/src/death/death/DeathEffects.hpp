#pragma once

#include <BodyFace.hpp>
#include <EvolutionEffects.hpp>
#include <RulesetRandom.hpp>
#include <ScenePrims.hpp>

#include <glm/glm.hpp>

#include <cstdint>
#include <optional>
#include <vector>

#include "death/death/DeathIris.hpp"
#include "death/death/DeathShards.hpp"
#include "death/death/RebirthEgg.hpp"

namespace dwe::app {

// What one drawn frame of the effects needs to know of the scene.
struct DeathView {
  ScenePrimFrame frame;
  // The scene's projection distance (VIEWPORT_DISTANCE).
  float focalLength = 1000.0F;
  rhi::TextureId white{};
  // ETCDAT/SPOT256.TIM, every drawn texel opaque.
  std::optional<rhi::TextureId> glow;
  // ETCDAT/DEFEFF.TIM with its palette 1.
  std::optional<rhi::TextureId> spark;
};

// The death's flashes (renderEFEFlash) and each one's sideways move (setEFEFlashOffset), in world
// units at its point.
struct DeathFlashList {
  std::vector<EvolutionFlash> flashes;
  std::vector<float> offsets;
};

// The visual effects of the death (dooa.c: DOOA_tickDissolve and the shard effect,
// DOOA_updateShards) and of the rebirth (DOOA_tickRebirth, DOOA_renderRebirth, doo2.c): the body
// turns to wireframe in waves while its faces break off and fall, a light comes down where it
// stood, the shards flicker, rise in a spiral and close into the egg, which fills in, flashes,
// throws sparks and breaks in pieces around the new baby.
class DeathEffects {
public:
  // Nothing drawn or waiting; the effects' own rand() starts from this state.
  void start(std::uint32_t seed);
  void clear();

  // DOOA_tickDissolve on this frame (counted from the death's start), after the scene's own step:
  // the wireframe waves and their shards (0x69 to 0x8C), the light coming down (0xD2 to 0x135)
  // and the flicker of the shards (0x135).
  void dissolveStep(std::int32_t frame, const EvolutionBody& body, const DeathPartner& partner);
  // DOOA_tickRebirth on this frame of the rebirth; `eggSlot` picks the egg of the model, six pieces
  // each: a base egg of TAMA.TMD (REINCARNATE_BABY_TYPE's), or 0 for an egg with its own model.
  void rebirthStep(std::int32_t frame, std::int32_t eggSlot,
                   const std::vector<std::vector<BodyFace>>* egg);
  // The objects the scene made tick: the shards (DOOA_updateShards), the flashes (tickEFEFlash)
  // and the egg's broken pieces (DOO2_tickShardSet).
  void tickObjects();

  // Egg pieces broken since the last call: each plays the sparkle sound.
  [[nodiscard]] std::int32_t takePieceBreaks() { return egg_.takePieceBreaks(); }

  // PARTNER_WIREFRAME_TOTAL: how many of 16 of the body's faces are drawn textured; 16 is the body
  // as usual, drawn by the field.
  [[nodiscard]] std::int32_t bodyShare() const { return shards_.bodyShare(); }
  [[nodiscard]] const std::vector<DeathShard>& shards() const { return shards_.shards(); }
  [[nodiscard]] bool flicker() const { return shards_.flicker(); }
  [[nodiscard]] std::int32_t shardState() const { return shards_.state(); }
  [[nodiscard]] const std::vector<EvolutionFlash>& flashes() const { return flashes_.flashes; }
  [[nodiscard]] std::int32_t eggShare() const { return egg_.share(); }
  [[nodiscard]] bool eggShown() const { return egg_.shown(); }
  [[nodiscard]] const std::vector<EggShardSet>& eggShards() const { return egg_.shards(); }
  [[nodiscard]] std::int32_t streaks() const { return egg_.streaks(); }

  // The frame's primitives, back to front: the wireframe body, the shards, the flashes, the egg,
  // its broken pieces and the sparks.
  [[nodiscard]] std::vector<ScenePrim> draw(const EvolutionBody& body, const DeathView& view);

private:
  ruleset::Random random_{0};
  DeathShards shards_;
  RebirthEgg egg_;
  DeathFlashList flashes_;
};

} // namespace dwe::app
