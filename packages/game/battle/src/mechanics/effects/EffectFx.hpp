#pragma once

#include <EffectGeometry.hpp>
#include <EffectShapes.hpp>

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string_view>
#include <vector>

#include "mechanics/effects/EffectRolls.hpp"
#include "mechanics/effects/EffectSlot.hpp"

namespace dwe::game::battle {

struct EffectOp;

// The technique effects' own lights and dust (battle_effect.c: the particle emitters; efe.c: the
// clouds and flashes): what their sub-ops add, one frame of them after the scripts
// (BTL_tickEFEEngine: BTL_tickParticleEmitters; the clouds and flashes as the world's objects that
// follow), and their draws after the render scripts.
class EffectFx {
public:
  // false for a sub-op that is not theirs.
  bool add(const EffectOp& op, std::string_view name, const std::vector<std::int32_t>& args);
  void tick(std::span<const EffectSlot> slots, EffectRolls& rolls);
  void render(std::vector<EffectDraw>& draws) const;

private:
  // A particle of an emitter (battle_effect.c: EfeParticle): how far it still is from where it
  // ends, its speed, its direction scaled to the emitter's start offset and where it set off, in
  // the original's 16-bit fields.
  struct Particle {
    std::int16_t distance = 0;
    std::int16_t velocity = 0;
    EffectVector direction;
    EffectVector position;
  };

  // battle_effect.c: EfeParticleEffect: the instance it follows, its frames left, its kind and
  // colour bytes, and its particles (the last stays empty: the search for a free one stops there).
  struct Emitter {
    std::size_t slot = 0;
    std::uint32_t instance = 0;
    std::int16_t frames = 0;
    std::int16_t startOffset = 0;
    std::int16_t startVelocity = 0;
    std::int16_t acceleration = 0;
    EffectVector color;
    std::int8_t kind = 0;
    std::array<Particle, 21> particles{};
  };

  // efe.c: CloudFXEntry: its frame and ground point, and the slot that made it.
  struct Cloud {
    std::size_t slot = 0;
    std::int32_t state = 0;
    std::int32_t x = 0;
    std::int32_t z = 0;
  };

  // efe.c: EfeFlashData, and the slot that made it.
  struct Flash {
    std::size_t slot = 0;
    EffectVector position;
    std::int32_t progress = 0;
    std::int32_t frames = 0;
    std::int32_t mode = 0;
    std::int32_t fixedDepth = 0;
    EffectVector colorStart;
    EffectVector colorEnd;
    std::int32_t sizeStart = 0;
    std::int32_t sizeEnd = 0;
  };

  void addEmitter(const EffectOp& op, const std::vector<std::int32_t>& args);
  void addCloud(const EffectOp& op, const std::vector<std::int32_t>& args);
  void addFlash(const EffectOp& op, const std::vector<std::int32_t>& args);
  static void tickEmitter(std::optional<Emitter>& emitter, std::span<const EffectSlot> slots,
                          EffectRolls& rolls);
  [[nodiscard]] static EffectFlash flashShape(const Flash& flash);
  static void renderEmitter(const Emitter& emitter, std::vector<EffectDraw>& draws);

  // BTL_initializeParticleEmitters, initializeCloudFXData and initializeFlashData: 4 emitters, 60
  // clouds and 12 flashes.
  std::array<std::optional<Emitter>, 4> emitters_;
  std::array<std::optional<Cloud>, 60> clouds_;
  std::array<std::optional<Flash>, 12> flashes_;
};

} // namespace dwe::game::battle
