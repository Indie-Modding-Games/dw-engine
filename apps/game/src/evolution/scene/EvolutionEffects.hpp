#pragma once

#include <dwe/ruleset/random.hpp>

#include <glm/glm.hpp>

#include <cstddef>
#include <cstdint>
#include <optional>
#include <vector>

#include "body_face.hpp"
#include "evolution/scene/EvolutionPrims.hpp"
#include "scene_prims.hpp"

namespace dwe::app {

// The partner as the evolution's effects see it: where its bones are and the faces of each, posed
// in the world now.
class EvolutionBody {
public:
  EvolutionBody() = default;
  EvolutionBody(const EvolutionBody&) = delete;
  EvolutionBody& operator=(const EvolutionBody&) = delete;
  EvolutionBody(EvolutionBody&&) = delete;
  EvolutionBody& operator=(EvolutionBody&&) = delete;
  virtual ~EvolutionBody() = default;

  // The origin of a bone (calculateBoneMatrix's translation); nothing for a bone the model lacks.
  [[nodiscard]] virtual std::optional<glm::vec3> bonePoint(std::uint32_t bone) const = 0;
  // The faces of one bone; none for a bone without an object (DIGIMON_SKELETONS objIndex -1).
  [[nodiscard]] virtual std::vector<BodyFace> boneFaces(std::uint32_t bone) const = 0;
  // How many bones the model has (DIGIMON_DATA boneCount).
  [[nodiscard]] virtual std::uint32_t boneCount() const = 0;
};

// An expanding square on the ground (EVL_spawnParticle).
struct EvolutionRing {
  glm::ivec3 color{0};
  std::int32_t timer = 0;
};

// The faces of a broken bone flying apart (EVL_buildShardSet).
struct EvolutionShardSet {
  std::vector<BodyFace> faces;
  std::int32_t timer = 0;
};

// A ray from the body's middle through a broken bone (EVL_spawnSpark).
struct EvolutionSpark {
  std::uint32_t bone = 0;
  std::int32_t timer = 0;
};

// The images the effects draw with.
struct EvolutionImages {
  rhi::TextureId white{};
  // ETCDAT/SPOT256.TIM (128 x 128), alpha 255 wherever drawn.
  std::optional<rhi::TextureId> glow;
  // ETCDAT/DEFEFF.TIM with its palette 1 (256 x 48), alpha 255 wherever drawn.
  std::optional<rhi::TextureId> spark;
};

// What one drawn frame of the effects needs to know of the scene.
struct EvolutionView {
  ScenePrimFrame frame;
  // The scene's projection distance (VIEWPORT_DISTANCE).
  float focalLength = 1000.0F;
  EvolutionImages images;
};

// The body's bones as the effects break them: the order, how many broke and which are wired, how
// much of the whole body is textured and how far its palette moved toward white.
struct EvolutionBones {
  std::uint32_t boneCount = 0;
  glm::vec3 feet{0.0F};
  std::vector<std::uint32_t> order;
  std::size_t broken = 0;
  std::vector<bool> wired;
  std::int32_t bodyShare = 16;
  glm::vec3 lift{0.0F};
};

// The effects' objects and the sounds of slot 8 not yet taken.
struct EvolutionObjects {
  std::vector<EvolutionRing> rings;
  std::vector<EvolutionShardSet> shards;
  std::vector<EvolutionSpark> sparks;
  std::vector<EvolutionFlash> flashes;
  std::vector<std::int32_t> sounds;
};

// The visual effects of the evolution scene (evl.c: EVL_tickEvoSequence and its objects): the
// bones break one by one in a random order into shards that fly apart, each leaving its bone as a
// wireframe, a ray from the body's middle and a flash; green squares spread on the ground; the
// palette brightens; flashes grow over the body before the new form shows, and the new form fills
// in from a wireframe.
class EvolutionEffects {
public:
  // EVL_initEvoSequence: the order the bones 1 to boneCount - 1 break in, from the original's
  // rand() with this state; the squares centre on the partner's feet.
  void start(std::uint32_t boneCount, glm::vec3 feet, std::uint32_t seed);
  // Nothing left drawn or waiting (EVL_releaseAllParticles; state 3).
  void clear();

  // State 1 ends (frame 0x6a): the first bone breaks.
  void burst(std::int32_t frame, const EvolutionBody& body);
  // State 2 on this frame of the scene.
  void step(std::int32_t frame, const EvolutionBody& body);
  // The objects the scene made tick (EVL_tickParticle, EVL_tickShardSet, EVL_tickSpark,
  // tickEFEFlash).
  void tickObjects();

  // The scene's sounds of slot 8 since the last call (a breaking bone's).
  [[nodiscard]] std::vector<std::int32_t> takeSounds();

  // PARTNER_WIREFRAME_SUB[bone] is 0: the bone is drawn as wireframe.
  [[nodiscard]] bool boneWired(std::uint32_t bone) const;
  // PARTNER_WIREFRAME_TOTAL: how many of 16 of the whole body's faces are drawn textured, 16 when
  // the body is drawn as usual.
  [[nodiscard]] std::int32_t bodyShare() const { return bones_.bodyShare; }
  // EVL_brightenDigimonClut on this frame: how far toward white each channel moved.
  [[nodiscard]] glm::vec3 lift() const { return bones_.lift; }

  [[nodiscard]] const std::vector<EvolutionRing>& rings() const { return objects_.rings; }
  [[nodiscard]] const std::vector<EvolutionShardSet>& shards() const { return objects_.shards; }
  [[nodiscard]] const std::vector<EvolutionSpark>& sparks() const { return objects_.sparks; }
  [[nodiscard]] const std::vector<EvolutionFlash>& flashes() const { return objects_.flashes; }
  // The bones in the order they break.
  [[nodiscard]] const std::vector<std::uint32_t>& order() const { return bones_.order; }

  // The frame's primitives, back to front: the squares, the shards, the rays, the flashes and the
  // wireframe (and the textured faces) of the body.
  [[nodiscard]] std::vector<ScenePrim> draw(const EvolutionBody& body, const EvolutionView& view);

private:
  void breakNext(std::int32_t frame, const EvolutionBody& body);

  ruleset::Random random_{0};
  EvolutionBones bones_;
  EvolutionObjects objects_;
};

} // namespace dwe::app
