#pragma once

#include <CoreError.hpp>
#include <Ruleset.hpp>

#include <cstdint>
#include <map>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

// Species traits (apps/docs/architecture/rulesets.md, «Traits»): the optional `traits` section
// defines them and a species patch (`trait: <id>`) gives one to a species. Only the partner has
// them: the traits of the forms of its current life, while their level limit holds.
namespace dwe::ruleset {

struct SpeciesExtra;

inline constexpr std::string_view TraitsSection = "traits";

// A damage rise while the fighter's HP is below a share of its max.
struct LowHpRise {
  std::int32_t belowPercent = 0;
  std::int32_t damagePercent = 0;

  friend bool operator==(const LowHpRise&, const LowHpRise&) = default;
};

struct StatusImmunity {
  bool poison = false;
  bool confusion = false;
  bool stun = false;
  bool flatten = false;

  friend bool operator==(const StatusImmunity&, const StatusImmunity&) = default;
};

// What traits change; every percentage is a signed change, 0 changes nothing. The effects of
// several traits add up (combinedEffects).
struct TraitEffects {
  std::int32_t foodFillPercent = 0;
  std::int32_t trainingTirednessPercent = 0;
  std::int32_t sicknessChancePercent = 0;
  std::int32_t injuryChancePercent = 0;
  std::int32_t sleepLaterHours = 0;
  std::int32_t learnRollBonus = 0;
  std::int32_t toiletIntervalPercent = 0;
  std::int32_t happinessLossPercent = 0;
  std::vector<LowHpRise> lowHp = {};
  std::int32_t firstHitDamagePercent = 0;
  // Replaces the fighter's critical chance where criticals exist.
  std::optional<std::int32_t> criticalChancePercent = {};
  std::int32_t versusDamagePercent = 0;
  std::int32_t statusChancePercent = 0;
  std::int32_t meleeDamagePercent = 0;
  std::int32_t rangedDamagePercent = 0;
  std::int32_t areaDamagePercent = 0;
  std::int32_t damageTakenPercent = 0;
  std::int32_t statusDurationPercent = 0;
  StatusImmunity statusImmunity = {};
  std::int32_t mpCostPercent = 0;
  std::int32_t enemyAccuracyPoints = 0;

  friend bool operator==(const TraitEffects&, const TraitEffects&) = default;
};

struct Trait {
  std::string id;
  // In force only while the partner's level (1 baby to 6 mega) is at most this.
  std::optional<std::int32_t> untilLevel = {};
  TraitEffects effects = {};

  [[nodiscard]] bool holdsAt(std::int32_t level) const {
    return !untilLevel || level <= *untilLevel;
  }
};

struct TraitRules {
  std::vector<Trait> traits = {};
  // Species id -> trait id, from the species patches.
  std::map<std::string, std::string, std::less<>> speciesTraits = {};

  [[nodiscard]] bool empty() const { return traits.empty(); }
  [[nodiscard]] const Trait* find(std::string_view id) const;
  // The trait a species has, or nullptr.
  [[nodiscard]] const Trait* traitOf(std::string_view species) const;
};

// A trait in force and the form it comes from.
struct TraitInForce {
  Trait trait;
  std::string species;
};

// Reads the section alone (no species).
core::Result<TraitRules> readTraitRules(const Section& section);

// The ruleset's traits and the species that have them; nothing when it has no traits section. A
// species patch naming a trait the section lacks is an error.
core::Result<TraitRules> readTraitRules(const Ruleset& ruleset);
// The same with the species patches already read.
core::Result<TraitRules> readTraitRules(const Ruleset& ruleset, const SpeciesExtra& extra);

core::Result<void> checkTraitsSection(const Section& section);

// The traits of these forms (oldest first), each once, from the first form that has it, keeping
// those whose level limit holds at `level`.
[[nodiscard]] std::vector<TraitInForce>
traitsInForce(const TraitRules& rules, std::span<const std::string> forms, std::int32_t level);

[[nodiscard]] TraitEffects combinedEffects(std::span<const TraitInForce> traits);

// A versus fighter's effects: only the trait of its own species, from the ruleset alone.
[[nodiscard]] TraitEffects speciesEffects(const TraitRules& rules, std::string_view species,
                                          std::int32_t level);

// value changed by a signed percentage, rounded to the nearest (8 with -12 is 7).
[[nodiscard]] std::int32_t withPercent(std::int32_t value, std::int32_t percent);

} // namespace dwe::ruleset
