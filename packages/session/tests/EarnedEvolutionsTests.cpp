#include <CoreYaml.hpp>
#include <EarnedEvolutions.hpp>
#include <Ruleset.hpp>
#include <RulesetRandom.hpp>

#include <doctest/doctest.h>

#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

using dwe::ruleset::Random;
using dwe::session::EarnedEvolution;
using dwe::session::earnedTarget;
using dwe::session::EarnedTrigger;
using dwe::session::readEarnedEvolutions;

namespace {

dwe::ruleset::Section earnedSectionOf(std::string_view text) {
  auto node = dwe::core::parseYaml(text);
  REQUIRE(node.has_value());
  return {.name = "earned_evolutions",
          .owner = "test",
          .file = "earned_evolutions.yaml",
          .node = std::move(*node)};
}

} // namespace

TEST_CASE("earned evolutions read their rules and refuse an unknown trigger or percent") {
  const auto rules = readEarnedEvolutions(earnedSectionOf(R"(evolutions:
  - { on: lost_life, from: [a, b], chance_percent: 30, to: c }
  - { on: lost_life, chance_percent: 100, to: d }
)"));
  REQUIRE(rules.has_value());
  REQUIRE(rules->size() == 2);
  CHECK((*rules)[0].from == std::vector<std::string>{"a", "b"});
  CHECK((*rules)[0].chancePercent == 30);
  CHECK((*rules)[1].from.empty());
  CHECK((*rules)[1].to == "d");
  CHECK_FALSE(readEarnedEvolutions(earnedSectionOf(R"(evolutions:
  - { on: won_battle, chance_percent: 30, to: c }
)"))
                  .has_value());
  CHECK_FALSE(readEarnedEvolutions(earnedSectionOf(R"(evolutions:
  - { on: lost_life, chance_percent: 101, to: c }
)"))
                  .has_value());
}

TEST_CASE(
    "an earned evolution rolls only for its forms, never into the form it is, first hit wins") {
  const std::vector<EarnedEvolution> rules{
      {.on = EarnedTrigger::LostLife,
       .from = {"a"},
       .chancePercent = 0,
       .to = "never",
       .minStats = {}},
      {.on = EarnedTrigger::LostLife,
       .from = {"a", "b"},
       .chancePercent = 100,
       .to = "c",
       .minStats = {}},
      {.on = EarnedTrigger::LostLife, .from = {}, .chancePercent = 100, .to = "d", .minStats = {}}};
  Random random{7};
  CHECK(earnedTarget(rules, EarnedTrigger::LostLife, "a", {}, random) ==
        std::optional<std::string>{"c"});
  CHECK(earnedTarget(rules, EarnedTrigger::LostLife, "x", {}, random) ==
        std::optional<std::string>{"d"});
  CHECK(earnedTarget(rules, EarnedTrigger::LostLife, "d", {}, random) == std::nullopt);
  CHECK(earnedTarget({}, EarnedTrigger::LostLife, "a", {}, random) == std::nullopt);
}

TEST_CASE("an earned evolution's chance hits about its percent") {
  const std::vector<EarnedEvolution> rules{
      {.on = EarnedTrigger::LostLife, .from = {}, .chancePercent = 25, .to = "c", .minStats = {}}};
  Random random{1234};
  int hits = 0;
  for (int roll = 0; roll < 4'000; ++roll) {
    hits += earnedTarget(rules, EarnedTrigger::LostLife, "a", {}, random).has_value() ? 1 : 0;
  }
  CHECK(hits > 900);
  CHECK(hits < 1'100);
}

TEST_CASE("an earned evolution with a stat check fires only for a partner whose stats reach it") {
  const auto read = readEarnedEvolutions(earnedSectionOf(R"(evolutions:
  - { on: lost_life, chance_percent: 100, to: c, min_stats: { offense: 300, brain: 200 } }
)"));
  REQUIRE(read.has_value());
  using dwe::game::partner::Stat;
  CHECK(read->front().minStats[Stat::Offense] == 300);
  CHECK(read->front().minStats[Stat::Hp] == 0);
  Random random{3};
  dwe::game::partner::StatBlock stats;
  stats[Stat::Offense] = 300;
  stats[Stat::Brain] = 199;
  CHECK(earnedTarget(*read, EarnedTrigger::LostLife, "a", stats, random) == std::nullopt);
  stats[Stat::Brain] = 200;
  CHECK(earnedTarget(*read, EarnedTrigger::LostLife, "a", stats, random) ==
        std::optional<std::string>{"c"});
  CHECK_FALSE(readEarnedEvolutions(earnedSectionOf(R"(evolutions:
  - { on: lost_life, chance_percent: 100, to: c, min_stats: { charm: 3 } }
)"))
                  .has_value());
  CHECK_FALSE(readEarnedEvolutions(earnedSectionOf(R"(evolutions:
  - { on: lost_life, chance_percent: 100, to: c, min_stats: { hp: -1 } }
)"))
                  .has_value());
}
