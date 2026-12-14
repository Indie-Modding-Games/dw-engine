#pragma once

#include <CoreError.hpp>
#include <Ruleset.hpp>

#include <array>
#include <cstdint>
#include <optional>
#include <string_view>
#include <vector>

// Player level perks (apps/docs/architecture/rulesets.md, «Player level perks»): the optional
// `tamer_perks` section lists, per player level, knobs that change a few systems. The value in
// force for a knob is the one of the highest listed level at most the player's that sets it.
namespace dwe::ruleset {

inline constexpr std::string_view TamerPerksSection = "tamer_perks";
inline constexpr std::int32_t HighestPerkLevel = 10;

// What the perks change; 0 changes nothing.
struct PerkKnobs {
  // The partner's HP and MP regained, in percent of their max, per game hour the player walks.
  std::int32_t moveRegenPercentPerHour = 0;
  // Added to the fishing line's strength.
  std::int32_t fishingLineBonus = 0;
  // A signed change of the bits a won battle gives.
  std::int32_t battleBitsPercent = 0;
  // Points added to the battle's technique-learning roll (with a trait's).
  std::int32_t learnRollBonus = 0;
  // Hours of life added to each new egg.
  std::int32_t birthLifetimeHours = 0;

  friend bool operator==(const PerkKnobs&, const PerkKnobs&) = default;
};

// A knob's YAML key and its field.
struct PerkKnob {
  std::string_view key;
  std::int32_t PerkKnobs::* field;
};

inline constexpr std::array PerkKnobList{
    PerkKnob{"move_regen_percent_per_hour", &PerkKnobs::moveRegenPercentPerHour},
    PerkKnob{"fishing_line_bonus", &PerkKnobs::fishingLineBonus},
    PerkKnob{"battle_bits_percent", &PerkKnobs::battleBitsPercent},
    PerkKnob{"learn_roll_bonus", &PerkKnobs::learnRollBonus},
    PerkKnob{"birth_lifetime_hours", &PerkKnobs::birthLifetimeHours},
};

// A listed level and the knobs it sets (in PerkKnobList's order; nothing for one it leaves).
struct PerkLevel {
  std::int32_t level = 0;
  std::array<std::optional<std::int32_t>, PerkKnobList.size()> knobs{};
};

struct TamerPerkRules {
  // By level, lowest first.
  std::vector<PerkLevel> levels;

  [[nodiscard]] bool empty() const { return levels.empty(); }
  // The knobs in force at a player level.
  [[nodiscard]] PerkKnobs at(std::int32_t tamerLevel) const;
};

core::Result<TamerPerkRules> readTamerPerkRules(const Section& section);
// Nothing when the ruleset has no tamer_perks section.
core::Result<TamerPerkRules> readTamerPerkRules(const Ruleset& ruleset);
core::Result<void> checkTamerPerksSection(const Section& section);

} // namespace dwe::ruleset
