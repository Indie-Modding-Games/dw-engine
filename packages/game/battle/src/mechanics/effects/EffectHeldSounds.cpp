#include "mechanics/effects/EffectHeldSounds.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>

namespace dwe::game::battle {

namespace {

// The held sounds the original tracks at once (battle_effect.c: EFE_SOUND_DATA).
constexpr std::size_t HeldSoundCount = 10;
// The sounds BTL_playEFESound plays with playSound2 and keeps the voice of.
constexpr std::array<std::int32_t, 4> HeldSounds = {0x12, 0x20, 0x21, 0x22};

} // namespace

EffectHeldSounds::EffectHeldSounds(EffectSounds& sounds)
    : sounds_(&sounds), held_(HeldSoundCount) {}

// battle_effect.c: BTL_playEFESound.
void EffectHeldSounds::play(std::size_t slot, std::size_t subEffect, std::int32_t sound) {
  if (sound < 0) {
    return;
  }
  if (!std::ranges::contains(HeldSounds, sound)) {
    sounds_->play(slot, sound);
    return;
  }
  const auto free = std::ranges::find_if(held_, [](const auto& held) { return !held.has_value(); });
  if (free == held_.end()) {
    return;
  }
  if (const std::optional<std::int64_t> voice = sounds_->playHeld(slot, sound)) {
    *free = Held{.voice = *voice, .slot = slot, .subEffect = subEffect};
  }
}

void EffectHeldSounds::releaseEnded(std::span<const EffectSlot> slots) {
  for (std::optional<Held>& held : held_) {
    if (held &&
        slots[held->slot].frameOf(slots[held->slot].subEffects[held->subEffect].instance) < 0) {
      sounds_->stop(held->voice);
      held.reset();
    }
  }
}

// BTL_stopEFESounds only ever looks at the first entry (it never moves its pointer); the runner
// stops them all, so no held sound outlives the battle.
void EffectHeldSounds::stopAll() {
  for (std::optional<Held>& held : held_) {
    if (held) {
      sounds_->stop(held->voice);
      held.reset();
    }
  }
}

} // namespace dwe::game::battle
