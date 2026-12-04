#pragma once

#include <dwe/ruleset/random.hpp>

#include <glm/glm.hpp>

#include <array>
#include <cstdint>
#include <optional>
#include <vector>

#include "evolution/scene/EvolutionEffects.hpp"
#include "scene_prims.hpp"

namespace dwe::app {

// A face broken off the dying partner (dooa.c: DooaShard and DooaShardQuad), in the original's axes
// (Y down) and units: its corners around its centre, the centre from the partner's feet.
struct DeathShard {
  std::uint8_t count = 3;
  std::array<glm::ivec3, 4> vertex{};
  std::array<glm::vec2, 4> uvs{};
  rhi::TextureId texture{};
  glm::ivec3 centre{0};
  std::int32_t fallSpeed = 0;
  // 4096 for 1: how far out from the axis the centre is drawn.
  std::int32_t radius = 0;
  std::int32_t rotY = 0;
  std::int32_t spin = 0;
  std::int32_t spinMax = 0;
  std::int32_t targetRadius = 0;
  std::int32_t dropDepth = 0;
  // Frames before it shrinks; -1 once it is gone.
  std::int32_t delay = 0;
  std::int32_t axisDistance = 1;
};

// The partner as the death's effects see it: where it stands and how tall it is.
struct DeathPartner {
  glm::vec3 feet{0.0F};
  float height = 0.0F;
};

// The death's body and its shards (dooa.c: DOOA_SHARD_EFFECT, DOOA_updateShards): the body turns
// to wireframe in waves while its faces break off and fall; at the rebirth the shards rise in a
// spiral and close into the egg.
class DeathShards {
public:
  void clear();

  // DOOA_tickDissolve's waves (0x69 to 0x8C), the body back whole (0xD1) and the flicker (0x135).
  void dissolve(std::int32_t frame, const EvolutionBody& body, const DeathPartner& partner,
                ruleset::Random& random);
  // DOOA_tickRebirth's shard states: they rise at 10, close in at 100 and go at 132.
  void rebirth(std::int32_t frame);
  // DOOA_updateShards.
  void tick(ruleset::Random& random);
  // DOOA_renderShards: each turned about the axis through the partner's feet.
  void draw(const ScenePrimFrame& frame, std::optional<rhi::TextureId> glow,
            std::vector<SortedPrim>& out) const;

  // PARTNER_WIREFRAME_TOTAL: how many of 16 of the body's faces are drawn textured.
  [[nodiscard]] std::int32_t bodyShare() const { return bodyShare_; }
  [[nodiscard]] const std::vector<DeathShard>& shards() const { return shards_; }
  [[nodiscard]] bool flicker() const { return flicker_; }
  [[nodiscard]] std::int32_t state() const { return state_; }
  // Where the shards hang (the partner's feet) and the partner's height stored with it.
  [[nodiscard]] glm::ivec3 anchor() const { return anchor_; }
  [[nodiscard]] float partnerHeight() const { return partnerHeight_; }

private:
  std::int32_t bodyShare_ = 16;
  glm::ivec3 anchor_{0};
  float partnerHeight_ = 0.0F;
  std::vector<DeathShard> shards_;
  std::int32_t state_ = 0;
  std::int32_t prevState_ = 0;
  bool flicker_ = false;
  glm::ivec3 color_{0x50};
};

} // namespace dwe::app
