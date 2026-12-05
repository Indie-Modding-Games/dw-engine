#pragma once

#include <EffectShapes.hpp>
#include <EffectSounds.hpp>
#include <HitParticles.hpp>

#include <cstdint>
#include <vector>

#include "mechanics/effects/EffectCamera.hpp"
#include "mechanics/effects/EffectFighters.hpp"
#include "mechanics/effects/EffectFx.hpp"
#include "mechanics/effects/EffectHeldSounds.hpp"
#include "mechanics/effects/EffectProbe.hpp"
#include "mechanics/effects/EffectRegisters.hpp"
#include "mechanics/effects/EffectRolls.hpp"

namespace dwe::game::battle {

// What the effect runner keeps: its slots and the parts the sub-ops work with.
struct EffectEngine {
  EffectEngine(EffectSounds& effectSounds, std::uint32_t seed)
      : rolls(seed), sounds(effectSounds) {}

  std::vector<EffectSlot> slots;
  EffectFighters fighters;
  EffectRolls rolls;
  // The battle's fighter particles (add_source_particles), or none.
  HitParticles* particles = nullptr;
  EffectCamera camera;
  EffectHeldSounds sounds;
  EffectFx fx;
  EffectProbe probe;
  EffectRegisters registers;
  std::vector<EffectDraw> draws;
  // battle_effect.c: BTL_disableMapLayer: the map is not drawn until the next tick
  // (BTL_tickEFEEngine enables it again first).
  bool mapHidden = false;
};

} // namespace dwe::game::battle
