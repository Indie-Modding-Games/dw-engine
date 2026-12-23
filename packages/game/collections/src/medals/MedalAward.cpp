#include <CollectionsMedalAward.hpp>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <optional>
#include <string>
#include <vector>

namespace dwe::game::collections {

namespace {

using Check = bool (*)(const AwardCondition&, const AwardFacts&);

std::int32_t rangeHeld(const AwardCondition& condition, const AwardFacts& facts,
                       std::int32_t wanted) {
  const std::int32_t end = condition.end.value_or(facts.rangeEnd(condition.kind));
  std::int32_t held = 0;
  for (std::int32_t number = condition.first.value_or(0); number < end && held < wanted; ++number) {
    if (facts.holds(condition.kind, number)) {
      ++held;
    }
  }
  return held;
}

AwardProgress rangeProgress(const AwardCondition& condition, const AwardFacts& facts) {
  const std::int32_t first = condition.first.value_or(0);
  const std::int32_t end = condition.end.value_or(facts.rangeEnd(condition.kind));
  const std::int32_t wanted = condition.atLeast.value_or(std::max(end - first, 0));
  return {.done = rangeHeld(condition, facts, wanted), .goal = wanted};
}

bool rangeHolds(const AwardCondition& condition, const AwardFacts& facts) {
  const AwardProgress progress = rangeProgress(condition, facts);
  return progress.goal > 0 && progress.done >= progress.goal;
}

bool numberHolds(const AwardCondition& condition, const AwardFacts& facts) {
  return condition.test.holds(facts.number(condition.kind));
}

bool statsHold(const AwardCondition& condition, const AwardFacts& facts) {
  for (std::size_t at = 0; at < AwardStatCount; ++at) {
    const auto& wanted = condition.stats.at(at);
    if (!wanted) {
      continue;
    }
    const NumberTest test{.comparison = condition.statsComparison, .value = *wanted};
    if (!test.holds(facts.stat(static_cast<AwardStat>(at)))) {
      return false;
    }
  }
  return true;
}

bool variableHolds(const AwardCondition& condition, const AwardFacts& facts) {
  return condition.test.holds(facts.variable(condition.number));
}

bool triggerHolds(const AwardCondition& condition, const AwardFacts& facts) {
  return facts.trigger(condition.number);
}

bool cupsHold(const AwardCondition& condition, const AwardFacts& facts) {
  return !condition.cups.empty() &&
         std::ranges::all_of(condition.cups,
                             [&](const std::string& cup) { return facts.cupWon(cup); });
}

bool clearedHolds(const AwardCondition& /*condition*/, const AwardFacts& facts) {
  return facts.gameCleared();
}

bool difficultyHolds(const AwardCondition& condition, const AwardFacts& facts) {
  return facts.difficulty() == condition.difficulty;
}

constexpr std::array<Check, 17> Checks{
    rangeHolds,  rangeHolds,   rangeHolds,      statsHold,   numberHolds,   numberHolds,
    numberHolds, numberHolds,  numberHolds,     numberHolds, variableHolds, triggerHolds,
    cupsHold,    clearedHolds, difficultyHolds, numberHolds, numberHolds,
};
static_assert(Checks.size() == static_cast<std::size_t>(AwardKind::DuelCards) + 1);

AwardProgress testProgress(const NumberTest& test, std::int64_t actual) {
  if (test.comparison == Comparison::Exactly || test.value <= 0) {
    return {.done = test.holds(actual) ? 1 : 0, .goal = 1};
  }
  return {.done = std::clamp<std::int64_t>(actual, 0, test.value), .goal = test.value};
}

AwardProgress statsProgress(const AwardCondition& condition, const AwardFacts& facts) {
  AwardProgress progress{.done = 0, .goal = 0};
  for (std::size_t at = 0; at < AwardStatCount; ++at) {
    if (const auto& wanted = condition.stats.at(at)) {
      const NumberTest test{.comparison = condition.statsComparison, .value = *wanted};
      ++progress.goal;
      progress.done += test.holds(facts.stat(static_cast<AwardStat>(at))) ? 1 : 0;
    }
  }
  return progress;
}

// The number a number condition compares; none for the other kinds.
std::optional<std::int64_t> numberOf(const AwardCondition& condition, const AwardFacts& facts) {
  switch (condition.kind) {
  case AwardKind::StoryVariable:
    return facts.variable(condition.number);
  case AwardKind::Money:
  case AwardKind::Year:
  case AwardKind::FishCaught:
  case AwardKind::CupsWonCount:
  case AwardKind::TamerLevel:
  case AwardKind::MedalsHeld:
  case AwardKind::CarerLevel:
  case AwardKind::DuelCards:
    return facts.number(condition.kind);
  case AwardKind::MovesLearned:
  case AwardKind::SpeciesRaised:
  case AwardKind::CardsHeld:
  case AwardKind::Stats:
  case AwardKind::CupsWon:
  case AwardKind::StoryTrigger:
  case AwardKind::GameCleared:
  case AwardKind::Difficulty:
    break;
  }
  return std::nullopt;
}

bool ranged(AwardKind kind) {
  return kind == AwardKind::MovesLearned || kind == AwardKind::SpeciesRaised ||
         kind == AwardKind::CardsHeld;
}

AwardProgress measured(const AwardCondition& condition, const AwardFacts& facts) {
  if (ranged(condition.kind)) {
    return rangeProgress(condition, facts);
  }
  if (const std::optional<std::int64_t> number = numberOf(condition, facts)) {
    return testProgress(condition.test, *number);
  }
  if (condition.kind == AwardKind::Stats) {
    return statsProgress(condition, facts);
  }
  if (condition.kind == AwardKind::CupsWon) {
    return {.done = std::ranges::count_if(
                condition.cups, [&](const std::string& cup) { return facts.cupWon(cup); }),
            .goal = static_cast<std::int64_t>(condition.cups.size())};
  }
  return {.done = 0, .goal = 1};
}

} // namespace

AwardProgress awardProgress(const AwardCondition& condition, const AwardFacts& facts) {
  AwardProgress progress = measured(condition, facts);
  progress.goal = std::max<std::int64_t>(progress.goal, 1);
  progress.done =
      awardHolds(condition, facts) ? progress.goal : std::min(progress.done, progress.goal - 1);
  return progress;
}

std::int64_t awardCount(const AwardCondition& condition, const AwardFacts& facts) {
  if (ranged(condition.kind)) {
    return rangeHeld(condition, facts, std::numeric_limits<std::int32_t>::max());
  }
  if (const std::optional<std::int64_t> number = numberOf(condition, facts)) {
    return *number;
  }
  const AwardProgress progress = measured(condition, facts);
  return condition.kind == AwardKind::Stats || condition.kind == AwardKind::CupsWon
             ? progress.done
             : (awardHolds(condition, facts) ? 1 : 0);
}

std::vector<AwardGoal> awardGoals(const AwardConditions& conditions, const AwardFacts& facts) {
  std::vector<AwardGoal> goals;
  goals.reserve(conditions.size());
  for (const AwardCondition& condition : conditions) {
    goals.push_back({.kind = condition.kind, .progress = awardProgress(condition, facts)});
  }
  return goals;
}

bool awardHolds(const AwardCondition& condition, const AwardFacts& facts) {
  const auto at = static_cast<std::size_t>(condition.kind);
  return at < Checks.size() && Checks.at(at)(condition, facts);
}

bool awardHolds(const AwardConditions& conditions, const AwardFacts& facts) {
  return !conditions.empty() && std::ranges::all_of(conditions, [&](const AwardCondition& each) {
    return awardHolds(each, facts);
  });
}

} // namespace dwe::game::collections
