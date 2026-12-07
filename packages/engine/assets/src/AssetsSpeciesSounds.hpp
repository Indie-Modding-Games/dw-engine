#pragma once

#include <array>
#include <cstdint>
#include <optional>
#include <string_view>

namespace dwe::assets {

// The sounds a species plays, by the key a species folder names them with
// (apps/docs/modding/species.md#sounds). Each one is a sound of the species' own banks: a voice in
// slot 3 (the partner's vlall entry) or a body sound in slot 4 (the entity's vball entry), at the
// value the original's clips play it with. The shared ones have no value in the original's species
// banks: their clips play them from the second system bank (slot 1), which a species without its
// own file still does.
struct SpeciesSoundEvent {
  std::string_view key;
  std::uint8_t slot = 0;
  std::uint8_t value = 0;
  // The second system bank's sound it replaces, for a shared one.
  std::optional<std::uint8_t> shared;
};

inline constexpr std::uint8_t SpeciesVoiceSlot = 3;
inline constexpr std::uint8_t SpeciesBodySlot = 4;
inline constexpr std::uint8_t SharedSoundSlot = 1;

inline constexpr std::array<SpeciesSoundEvent, 13> SpeciesSoundEvents{{
    {.key = "sleep", .slot = SpeciesVoiceSlot, .value = 48, .shared = std::nullopt},
    {.key = "happy", .slot = SpeciesVoiceSlot, .value = 49, .shared = std::nullopt},
    {.key = "scolded", .slot = SpeciesVoiceSlot, .value = 50, .shared = std::nullopt},
    {.key = "refuse", .slot = SpeciesVoiceSlot, .value = 51, .shared = std::nullopt},
    {.key = "complain", .slot = SpeciesVoiceSlot, .value = 52, .shared = std::nullopt},
    {.key = "cry", .slot = SpeciesBodySlot, .value = 53, .shared = std::nullopt},
    {.key = "charge", .slot = SpeciesBodySlot, .value = 54, .shared = std::nullopt},
    {.key = "attack", .slot = SpeciesBodySlot, .value = 55, .shared = std::nullopt},
    {.key = "step", .slot = SpeciesBodySlot, .value = 96, .shared = 16},
    {.key = "eat", .slot = SpeciesBodySlot, .value = 97, .shared = 0},
    {.key = "hit", .slot = SpeciesBodySlot, .value = 98, .shared = 2},
    {.key = "fall", .slot = SpeciesBodySlot, .value = 99, .shared = 3},
    {.key = "poop", .slot = SpeciesBodySlot, .value = 100, .shared = 7},
}};

// The event with this key, or nullptr.
const SpeciesSoundEvent* findSpeciesSoundEvent(std::string_view key);
// The event a species slot plays with this value, or nullptr.
const SpeciesSoundEvent* speciesSoundEventAt(std::int64_t slot, std::int64_t value);

} // namespace dwe::assets
