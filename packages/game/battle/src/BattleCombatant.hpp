#pragma once

#include <CoreError.hpp>
#include <Traits.hpp>

#include <array>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <map>
#include <optional>
#include <string>

namespace dwe::assets {
struct DigimonRow;
struct MapNpc;
} // namespace dwe::assets

namespace dwe::game::battle {

// The equipped moves of a fighter: four techniques and, in the fifth slot, the finisher (the
// design's four techniques, folder-battle.md §1; the original's data fills only the first three).
inline constexpr std::size_t TechniqueSlots = 4;
inline constexpr std::size_t EquippedSlots = 5;
inline constexpr std::size_t FinisherSlot = 4;
inline constexpr std::size_t SpeciesSpecials = 3;
inline constexpr std::size_t SpeciesMoves = 16;

// How the map's NPC records name an equipped move: the first move animation plus the index of the
// move in the species' list, or an empty slot (overworld.c: loadMapDigimon).
inline constexpr std::int32_t FirstMoveAnimation = 0x2E;
inline constexpr std::int32_t EmptyMoveAnimation = 0xFF;

// Digimon types (DIGIMON_DATA type).
enum class DigimonType : std::uint8_t { None = 0, Data = 1, Vaccine = 2, Virus = 3 };

// How a fighter paces itself between attacks (battle_main.c: BTL_applyChargeRequirement).
enum class ChargeMode : std::uint8_t { Aggressive = 0, Normal = 1, Cautious = 2 };

// A point on the battle ground, in world units and world axes (the field's,
// assets::toWorldPosition: the original's X and its Z negated).
struct Point {
  std::int32_t x = 0;
  std::int32_t z = 0;

  friend bool operator==(const Point&, const Point&) = default;
};

struct CombatStats {
  std::int32_t maxHp = 0;
  std::int32_t maxMp = 0;
  std::int32_t offense = 0;
  std::int32_t defense = 0;
  std::int32_t speed = 0;
  std::int32_t brain = 0;

  friend bool operator==(const CombatStats&, const CombatStats&) = default;
};

// A move id -> the catalog's variant of it.
using MoveVariants = std::map<std::string, std::size_t, std::less<>>;

// Everything the battle needs to know about one fighter before it starts. The session builds the
// partner's from the partner state; enemies come from the Digimon table and the map's NPC records
// (enemyFromMap).
struct Combatant {
  // The species: its id in the Digimon table.
  std::string species;
  std::int32_t level = 0;
  DigimonType type = DigimonType::None;
  std::array<std::optional<std::int32_t>, SpeciesSpecials> specials{};
  std::int32_t radius = 0;
  // The species data's node count (boneCount): where the hit sparks leave their particles.
  std::int32_t boneCount = 0;
  // The species data's height, which the effects over it scale with.
  std::int32_t height = 0;
  CombatStats stats;
  std::int32_t hp = 0;
  std::int32_t mp = 0;
  // Move ids from the moves table; the fourth is the finisher.
  std::array<std::optional<std::string>, EquippedSlots> moves{};
  // How much an enemy likes each slot (NPC movesPriority); unused for the partner.
  std::array<std::int32_t, EquippedSlots> movePriorities{};
  ChargeMode chargeMode = ChargeMode::Normal;
  // An enemy that only ever targets the partner (NPC flag at 0x2A).
  bool focusesPartner = false;
  // What beating it gives.
  std::int32_t bits = 0;
  std::optional<std::string> dropItem;
  std::int32_t dropChance = 0;
  // The species' move list, for learning in battle.
  std::array<std::optional<std::string>, SpeciesMoves> speciesMoves{};
  // The partner's own versions of moves (a ruleset's species patches: partner_moves): a move id
  // -> the catalog's variant of it (MoveCatalog::addVariant, addBoosted), used instead of the
  // table's.
  MoveVariants moveVariants;
  // Where it stands when the battle starts, in world axes, as every position of the battle.
  Point position;
  // Its species traits (ruleset Traits.hpp): the partner's, or a versus fighter's own species';
  // wild fighters, cup rivals and bosses have none.
  ruleset::TraitEffects traits{};
  // The player level perks: points added to its technique-learning roll, and the signed percent
  // change of the bits a won battle gives.
  std::int32_t learnRollBonus = 0;
  std::int32_t wonBitsPercent = 0;
};

// A charge mode stored as a number (an NPC record, the partner's state), clamped to a known mode.
ChargeMode chargeModeOf(std::int32_t stored);

// A combatant with the species' fields of a Digimon table entry filled in, and no stats.
Combatant combatantOf(const assets::DigimonRow& species);

// An enemy as the map places it: the species from the Digimon table and the stats, moves,
// priorities, charge mode and bits of its NPC record, standing at `position`: where the NPC stands
// on the field when the battle starts, in world axes.
core::Result<Combatant> enemyFromMap(const assets::DigimonRow& species, const assets::MapNpc& npc,
                                     Point position);

} // namespace dwe::game::battle
