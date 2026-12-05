#pragma once

#include <cstddef>
#include <cstdint>
#include <optional>

namespace dwe::game::battle {

// Where the effect scripts' sounds go: bank 8 of the sound player (battle_effect.c:
// BTL_playEFESound). A held sound keeps its voice so the runner can stop it when its sub-effect
// ends.
class EffectSounds {
public:
  EffectSounds() = default;
  EffectSounds(const EffectSounds&) = delete;
  EffectSounds& operator=(const EffectSounds&) = delete;
  EffectSounds(EffectSounds&&) = delete;
  EffectSounds& operator=(EffectSounds&&) = delete;
  virtual ~EffectSounds() = default;

  // The slot is the effect's (EffectRunner::load) that asks for the sound.
  virtual void play(std::size_t slot, std::int32_t sound) = 0;
  // The voice the sound plays on, or nothing when it did not play.
  virtual std::optional<std::int64_t> playHeld(std::size_t slot, std::int32_t sound) = 0;
  virtual void stop(std::int64_t voice) = 0;
};

// Sounds that play nothing: for an effect run only to know where it goes.
class SilentEffectSounds final : public EffectSounds {
public:
  void play(std::size_t /*slot*/, std::int32_t /*sound*/) override {}
  std::optional<std::int64_t> playHeld(std::size_t /*slot*/, std::int32_t /*sound*/) override {
    return std::nullopt;
  }
  void stop(std::int64_t /*voice*/) override {}
};

} // namespace dwe::game::battle
