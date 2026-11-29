#include <doctest/doctest.h>

#include <cstdint>
#include <optional>

#include "../../bench.hpp"
#include "mechanics/decisions/targeting.hpp"

namespace battle_test {

namespace {

// The partner against three enemies of the same special as its own (affinity x1, a target score
// weight of 10).
Bench trio(std::int32_t defenseA, std::int32_t defenseB, std::int32_t defenseC) {
  BattleSetup setup = duel(evenStats(500, 200), evenStats(500, defenseA));
  setup.enemies.push_back(
      fighterWith("foe_b", evenStats(500, defenseB), {"punch"}, {.x = 300, .z = 600}));
  setup.enemies.push_back(
      fighterWith("foe_c", evenStats(500, defenseC), {"punch"}, {.x = -300, .z = 600}));
  return Bench{std::move(setup)};
}

} // namespace

TEST_CASE("target score: the candidate's life left plus its defense out of 999 by the affinity") {
  Bench bench = trio(999, 500, 0);
  const BattleView view = bench.context().view();
  CHECK(targetScore(view, PartnerId, 1) == 100 + 100);
  CHECK(targetScore(view, PartnerId, 2) == 100 + 50);
  CHECK(targetScore(view, PartnerId, 3) == 100);
  bench.fighter(3).hp = 250;
  CHECK(targetScore(view, PartnerId, 3) == 50);
}

TEST_CASE(
    "the weakest: the lowest score, the first of a tie, never the current target or one down") {
  Bench bench = trio(300, 100, 100);
  const BattleView view = bench.context().view();
  WeakestChoice weakest = weakestOther(view, PartnerId);
  CHECK(weakest.fighter == std::optional<FighterId>{2});
  CHECK(weakest.score == 110);
  bench.fighter(PartnerId).target = 2;
  CHECK(weakestOther(view, PartnerId).fighter == std::optional<FighterId>{3});
  bench.fighter(3).hp = 0;
  CHECK(weakestOther(view, PartnerId).fighter == std::optional<FighterId>{1});
  bench.fighter(1).hp = 0;
  CHECK_FALSE(weakestOther(view, PartnerId).fighter.has_value());
}

TEST_CASE("the weakest: a defense far past the cap still leaves a target") {
  // BTL_getWeakestEnemy starts from 1000: within the cap no score gets there (100 + 20 * 100 / 10
  // at most), but an enemy's stats may pass it in dwe (enemy_difficulty.stat_cap 9999), and one
  // scoring 1000 or more was no target at all.
  Bench bench = trio(9999, 9999, 9999);
  const BattleView view = bench.context().view();
  CHECK(targetScore(view, PartnerId, 1) >= 1000);
  const WeakestChoice weakest = weakestOther(view, PartnerId);
  CHECK(weakest.fighter == std::optional<FighterId>{1});
  bench.fighter(2).stats.defense = 5000;
  CHECK(weakestOther(view, PartnerId).fighter == std::optional<FighterId>{2});
}

TEST_CASE("the hit chance: a speed past 999 evades no more than a speed gap of 999") {
  Bench bench{duel(evenStats(500, 0), evenStats(500, 999))};
  BattleContext context = bench.context();
  const MoveRef punch = Bench::move("punch");
  const std::int32_t atCap =
      bench.strategies.damage->hitChance(context.view(), PartnerId, 1, punch).percent;
  CHECK(atCap > 0);
  CHECK(atCap < 100);
  for (const std::int32_t speed : {1000, 2500, 9999}) {
    CAPTURE(speed);
    bench.fighter(1).stats.speed = speed;
    CHECK(bench.strategies.damage->hitChance(context.view(), PartnerId, 1, punch).percent == atCap);
  }
  bench.fighter(1).stats.speed = 500;
  CHECK(bench.strategies.damage->hitChance(context.view(), PartnerId, 1, punch).percent > atCap);
}

} // namespace battle_test
