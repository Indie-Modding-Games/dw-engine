#pragma once

#include <CoreError.hpp>
#include <CoreYaml.hpp>

#include <array>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

// When a medal of the medal table is given: a list of conditions that must all hold
// (apps/docs/modding/collections.md). The base medals keep the ruleset's medals section; these
// conditions are for the medals a pack adds.
namespace dwe::game::collections {

enum class AwardKind : std::uint8_t {
  MovesLearned,
  SpeciesRaised,
  CardsHeld,
  Stats,
  Money,
  Year,
  FishCaught,
  CupsWonCount,
  TamerLevel,
  MedalsHeld,
  StoryVariable,
  StoryTrigger,
  CupsWon,
  GameCleared,
  Difficulty,
  CarerLevel,
  DuelCards,
};

enum class Comparison : std::uint8_t { AtLeast, Exactly };

struct NumberTest {
  Comparison comparison = Comparison::AtLeast;
  std::int64_t value = 0;

  [[nodiscard]] bool holds(std::int64_t actual) const {
    return comparison == Comparison::Exactly ? actual == value : actual >= value;
  }
};

enum class AwardStat : std::uint8_t { Hp, Mp, Offense, Defense, Speed, Brain };
inline constexpr std::size_t AwardStatCount = 6;

struct AwardCondition {
  AwardKind kind = AwardKind::GameCleared;
  // The range kinds (moves, species, cards): the numbers from `first` up to `end` (not included),
  // and how many of them; every one of them without `atLeast`.
  std::optional<std::int32_t> first;
  std::optional<std::int32_t> end;
  std::optional<std::int32_t> atLeast;
  // The number kinds and the story variable.
  NumberTest test;
  Comparison statsComparison = Comparison::AtLeast;
  std::array<std::optional<std::int64_t>, AwardStatCount> stats{};
  // The story trigger's or variable's number.
  std::int32_t number = 0;
  // The cups that must all be won, by id.
  std::vector<std::string> cups;
  // The difficulty played on.
  std::string difficulty;
};

using AwardConditions = std::vector<AwardCondition>;

// What the conditions read from the game.
class AwardFacts {
public:
  AwardFacts() = default;
  AwardFacts(const AwardFacts&) = default;
  AwardFacts& operator=(const AwardFacts&) = default;
  AwardFacts(AwardFacts&&) = default;
  AwardFacts& operator=(AwardFacts&&) = default;
  virtual ~AwardFacts() = default;

  // Whether the number of a range kind holds (a move learned, a species raised, a card held).
  [[nodiscard]] virtual bool holds(AwardKind kind, std::int32_t number) const = 0;
  // Where a range kind ends when the condition gives no `end`.
  [[nodiscard]] virtual std::int32_t rangeEnd(AwardKind kind) const = 0;
  // The value of a number kind (money, year, fish, cups won, tamer level, medals held, carer
  // level).
  [[nodiscard]] virtual std::int64_t number(AwardKind kind) const = 0;
  [[nodiscard]] virtual std::int64_t stat(AwardStat stat) const = 0;
  [[nodiscard]] virtual std::int64_t variable(std::int32_t variable) const = 0;
  [[nodiscard]] virtual bool trigger(std::int32_t trigger) const = 0;
  [[nodiscard]] virtual bool cupWon(std::string_view cup) const = 0;
  [[nodiscard]] virtual bool gameCleared() const = 0;
  [[nodiscard]] virtual std::string difficulty() const = 0;
};

[[nodiscard]] bool awardHolds(const AwardCondition& condition, const AwardFacts& facts);
// Whether every condition holds; an empty list never does.
[[nodiscard]] bool awardHolds(const AwardConditions& conditions, const AwardFacts& facts);

// How far a condition is: `done` of `goal`. A yes-or-no condition is 0 or 1 of 1; one that holds is
// always full, one that does not never is.
struct AwardProgress {
  std::int64_t done = 0;
  std::int64_t goal = 1;
};

struct AwardGoal {
  AwardKind kind = AwardKind::GameCleared;
  AwardProgress progress;
};

[[nodiscard]] AwardProgress awardProgress(const AwardCondition& condition, const AwardFacts& facts);
[[nodiscard]] std::vector<AwardGoal> awardGoals(const AwardConditions& conditions,
                                                const AwardFacts& facts);
// The number a condition counts, past its goal too (the fish caught, the species raised...), for a
// medal's tiers; a yes-or-no condition counts 0 or 1.
[[nodiscard]] std::int64_t awardCount(const AwardCondition& condition, const AwardFacts& facts);
// The kind's name in an award list (moves_learned, money...).
[[nodiscard]] std::string_view awardKindName(AwardKind kind);

// A medal's `award` list; errors name the line.
core::Result<AwardConditions> parseAwardConditions(const core::YamlNode& node,
                                                   std::string_view context);

} // namespace dwe::game::collections
