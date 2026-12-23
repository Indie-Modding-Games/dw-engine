#include <CollectionsMedalAward.hpp>

#include <doctest/doctest.h>

#include <map>
#include <set>
#include <string>

namespace {

using dwe::game::collections::AwardConditions;
using dwe::game::collections::AwardFacts;
using dwe::game::collections::awardHolds;
using dwe::game::collections::AwardKind;
using dwe::game::collections::AwardStat;
using dwe::game::collections::parseAwardConditions;

class FakeFacts final : public AwardFacts {
public:
  std::set<std::int32_t> moves;
  std::map<AwardKind, std::int64_t> numbers;
  std::map<AwardStat, std::int64_t> stats;
  std::set<std::string, std::less<>> cups;
  std::set<std::int32_t> triggers;
  std::map<std::int32_t, std::int64_t> variables;
  bool cleared = false;
  std::string level = "normal";

  [[nodiscard]] bool holds(AwardKind kind, std::int32_t number) const override {
    return kind == AwardKind::MovesLearned && moves.contains(number);
  }
  [[nodiscard]] std::int32_t rangeEnd(AwardKind /*kind*/) const override { return 10; }
  [[nodiscard]] std::int64_t number(AwardKind kind) const override {
    return numbers.contains(kind) ? numbers.at(kind) : 0;
  }
  [[nodiscard]] std::int64_t stat(AwardStat stat) const override {
    return stats.contains(stat) ? stats.at(stat) : 0;
  }
  [[nodiscard]] std::int64_t variable(std::int32_t variable) const override {
    return variables.contains(variable) ? variables.at(variable) : 0;
  }
  [[nodiscard]] bool trigger(std::int32_t trigger) const override {
    return triggers.contains(trigger);
  }
  [[nodiscard]] bool cupWon(std::string_view cup) const override { return cups.contains(cup); }
  [[nodiscard]] bool gameCleared() const override { return cleared; }
  [[nodiscard]] std::string difficulty() const override { return level; }
};

AwardConditions conditions(std::string_view yaml) {
  auto node = dwe::core::parseYaml(yaml);
  REQUIRE(node);
  auto parsed = parseAwardConditions(*node, "test");
  REQUIRE_MESSAGE(parsed, (parsed ? std::string{} : parsed.error().message));
  return *parsed;
}

} // namespace

TEST_CASE("a range award counts the numbers held, all of them without at_least") {
  FakeFacts facts;
  facts.moves = {0, 1, 2};
  CHECK(awardHolds(conditions("- { kind: moves_learned, end: 3 }"), facts));
  CHECK_FALSE(awardHolds(conditions("- { kind: moves_learned }"), facts));
  CHECK(awardHolds(conditions("- { kind: moves_learned, at_least: 3 }"), facts));
  CHECK_FALSE(awardHolds(conditions("- { kind: moves_learned, first: 1, at_least: 3 }"), facts));
}

TEST_CASE("number awards compare at least or exactly") {
  FakeFacts facts;
  facts.numbers[AwardKind::Money] = 1000;
  CHECK(awardHolds(conditions("- { kind: money, at_least: 999 }"), facts));
  CHECK_FALSE(awardHolds(conditions("- { kind: money, exactly: 999 }"), facts));
  facts.numbers[AwardKind::CupsWonCount] = 100;
  CHECK(awardHolds(conditions("- { kind: cups_won_count, at_least: 100 }"), facts));
  CHECK_FALSE(awardHolds(conditions("- { kind: carer_level, at_least: 5 }"), facts));
  facts.numbers[AwardKind::CarerLevel] = 5;
  CHECK(awardHolds(conditions("- { kind: carer_level, at_least: 5 }"), facts));
  CHECK(awardKindName(AwardKind::CarerLevel) == "carer_level");
  facts.numbers[AwardKind::DuelCards] = 300;
  CHECK_FALSE(awardHolds(conditions("- { kind: duel_cards, at_least: 301 }"), facts));
  facts.numbers[AwardKind::DuelCards] = 301;
  CHECK(awardHolds(conditions("- { kind: duel_cards, at_least: 301 }"), facts));
}

TEST_CASE("the stats award checks only the stats it names") {
  FakeFacts facts;
  facts.stats[AwardStat::Hp] = 9999;
  facts.stats[AwardStat::Brain] = 500;
  CHECK(awardHolds(conditions("- { kind: stats, exactly: { hp: 9999 } }"), facts));
  CHECK_FALSE(awardHolds(conditions("- { kind: stats, at_least: { hp: 1, brain: 999 } }"), facts));
}

TEST_CASE("every condition of a list must hold") {
  FakeFacts facts;
  facts.cleared = true;
  const auto hardClear = conditions("- { kind: game_cleared }\n- { kind: difficulty, is: hard }");
  CHECK_FALSE(awardHolds(hardClear, facts));
  facts.level = "hard";
  CHECK(awardHolds(hardClear, facts));
}

TEST_CASE("cups, triggers and variables") {
  FakeFacts facts;
  facts.cups = {"grade_s", "my_pack:fire_cup"};
  facts.triggers = {257};
  facts.variables[121] = 2;
  CHECK(awardHolds(conditions("- { kind: cups_won, cups: [grade_s, my_pack:fire_cup] }"), facts));
  CHECK_FALSE(awardHolds(conditions("- { kind: cups_won, cups: [grade_s, grade_r] }"), facts));
  CHECK(awardHolds(conditions("- { kind: story_trigger, trigger: 257 }"), facts));
  CHECK(awardHolds(conditions("- { kind: story_variable, variable: 121, exactly: 2 }"), facts));
}

TEST_CASE("a malformed award list is an error with its reason") {
  for (const std::string_view yaml :
       {"[]", "- { kind: flying }", "- { kind: money }",
        "- { kind: money, at_least: 1, exactly: 2 }", "- { kind: game_cleared, extra: 1 }"}) {
    auto node = dwe::core::parseYaml(yaml);
    REQUIRE(node);
    CHECK_FALSE(parseAwardConditions(*node, "test"));
  }
}

TEST_CASE("each condition says how far it is, full once it holds and never before") {
  using dwe::game::collections::awardGoals;
  using dwe::game::collections::awardKindName;
  FakeFacts facts;
  facts.moves = {0, 4};
  facts.numbers[AwardKind::Money] = 300;
  facts.stats[AwardStat::Hp] = 600;
  facts.cups = {"grade_c"};
  const auto goals = awardGoals(conditions(R"(
- { kind: moves_learned, at_least: 5 }
- { kind: money, at_least: 1000 }
- { kind: stats, at_least: { hp: 500, mp: 500 } }
- { kind: cups_won, cups: [grade_c, grade_b] }
- { kind: game_cleared }
- { kind: money, exactly: 300 }
)"),
                                facts);
  REQUIRE(goals.size() == 6);
  CHECK(awardKindName(goals[0].kind) == "moves_learned");
  CHECK(goals[0].progress.done == 2);
  CHECK(goals[0].progress.goal == 5);
  CHECK(goals[1].progress.done == 300);
  CHECK(goals[1].progress.goal == 1000);
  CHECK(goals[2].progress.done == 1);
  CHECK(goals[2].progress.goal == 2);
  CHECK(goals[3].progress.done == 1);
  CHECK(goals[3].progress.goal == 2);
  CHECK(goals[4].progress.done == 0);
  CHECK(goals[4].progress.goal == 1);
  CHECK(goals[5].progress.done == 1);
  CHECK(goals[5].progress.goal == 1);
  facts.numbers[AwardKind::Money] = 5000;
  facts.cleared = true;
  const auto later = awardGoals(conditions(R"(
- { kind: money, at_least: 1000 }
- { kind: game_cleared }
- { kind: money, exactly: 300 }
)"),
                                facts);
  CHECK(later[0].progress.done == 1000);
  CHECK(later[1].progress.done == 1);
  CHECK(later[2].progress.done == 0);
}

TEST_CASE("a condition's count goes past its goal, for the tiers") {
  using dwe::game::collections::awardCount;
  FakeFacts facts;
  facts.moves = {0, 4, 7};
  facts.numbers[AwardKind::Money] = 5000;
  facts.cleared = true;
  const auto list = conditions(R"(
- { kind: moves_learned, at_least: 2 }
- { kind: money, at_least: 1000 }
- { kind: game_cleared }
- { kind: cups_won, cups: [grade_c, grade_b] }
)");
  CHECK(awardCount(list[0], facts) == 3);
  CHECK(awardCount(list[1], facts) == 5000);
  CHECK(awardCount(list[2], facts) == 1);
  CHECK(awardCount(list[3], facts) == 0);
}
