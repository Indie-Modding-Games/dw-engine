#pragma once

#include <EffectSounds.hpp>

#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <vector>

#include "mechanics/effects/EffectSlot.hpp"

namespace dwe::game::battle {

// The effect scripts' sounds (battle_effect.c: BTL_playEFESound) and the held ones, whose voice
// the runner stops when the sub-effect that played them ends (EFE_SOUND_DATA). They start free
// (BTL_clearEFESoundChannels, which the effect engine's setup calls).
class EffectHeldSounds {
public:
  explicit EffectHeldSounds(EffectSounds& sounds);

  void play(std::size_t slot, std::size_t subEffect, std::int32_t sound);
  // Stops the held sounds whose sub-effect's instance is free.
  void releaseEnded(std::span<const EffectSlot> slots);
  void stopAll();

private:
  struct Held {
    std::int64_t voice = 0;
    std::size_t slot = 0;
    std::size_t subEffect = 0;
  };

  EffectSounds* sounds_;
  std::vector<std::optional<Held>> held_;
};

} // namespace dwe::game::battle
