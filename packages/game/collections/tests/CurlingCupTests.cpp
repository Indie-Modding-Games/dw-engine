#include <CollectionsCup.hpp>
#include <CollectionsCurlingCup.hpp>

#include <doctest/doctest.h>

#include <cstdint>

namespace {

using dwe::game::collections::CurlingCupRules;
using dwe::game::collections::CurlingCupRun;
using dwe::game::collections::CurlingMode;

CurlingCupRules rules(CurlingMode mode, std::int32_t teams) {
  return {.mode = mode, .teams = teams, .rivals = {}};
}

} // namespace

TEST_CASE("a two-team singles curling cup is one quick match") {
  CurlingCupRun run(rules(CurlingMode::Singles, 2));
  CHECK(run.matchesInAll() == 1);
  REQUIRE(run.dueRival() == 1U);
  run.matchOver(5, 3);
  CHECK(run.over());
  CHECK(run.won());

  CurlingCupRun lost(rules(CurlingMode::Singles, 2));
  lost.matchOver(2, 4);
  CHECK(lost.over());
  CHECK_FALSE(lost.won());
}

TEST_CASE("a singles gauntlet ends at the first match lost") {
  CurlingCupRun run(rules(CurlingMode::Singles, 4));
  CHECK(run.matchesInAll() == 3);
  run.matchOver(4, 1);
  CHECK(run.dueRival() == 2U);
  run.matchOver(1, 1);
  CHECK(run.over());
  CHECK_FALSE(run.won());
  CHECK(run.matchesPlayed() == 2);
}

TEST_CASE("doubles add both matches of a meeting") {
  CurlingCupRun run(rules(CurlingMode::Doubles, 2));
  CHECK(run.matchesPerMeeting() == 2);
  run.matchOver(1, 4);
  CHECK(run.dueLeg() == 1);
  CHECK_FALSE(run.over());
  run.matchOver(6, 2);
  CHECK(run.over());
  CHECK(run.won());
}

TEST_CASE("free-for-all ranks the table by meetings won, then points") {
  CurlingCupRun run(rules(CurlingMode::FreeForAll, 4));
  run.matchOver(5, 0);
  run.matchOver(0, 2);
  run.matchOver(3, 1);
  CHECK_FALSE(run.over());
  run.settleOthers([](std::int32_t) { return 1; });
  REQUIRE(run.over());
  const auto table = run.standings();
  REQUIRE(table.size() == 4);
  CHECK(table.front().team == 0);
  CHECK(table.front().won == 2);
  CHECK(table.front().points == 8);
  CHECK(run.won());

  CurlingCupRun beaten(rules(CurlingMode::FreeForAll, 3));
  beaten.matchOver(0, 3);
  beaten.matchOver(0, 3);
  beaten.settleOthers([](std::int32_t) { return 0; });
  CHECK(beaten.over());
  CHECK_FALSE(beaten.won());
  CHECK(beaten.standings().back().team == 0);
}

TEST_CASE("free-for-all settles the other meetings round by round") {
  CurlingCupRun run(rules(CurlingMode::FreeForAll, 4));
  const auto rolled = [](std::int32_t limit) { return limit - 1; };
  const auto wins = [&run] {
    std::int32_t total = 0;
    for (const auto& team : run.standings()) {
      total += team.won;
    }
    return total;
  };
  run.matchOver(2, 1);
  run.settleOthers(rolled);
  CHECK(wins() == 2);
  CHECK(run.standings().back().team == 1);
  run.settleOthers(rolled);
  CHECK(wins() == 2);
  run.matchOver(2, 1);
  run.settleOthers(rolled);
  CHECK(wins() == 4);
  CHECK_FALSE(run.over());
  run.matchOver(2, 1);
  run.settleOthers(rolled);
  CHECK(wins() == 6);
  CHECK(run.over());
}
