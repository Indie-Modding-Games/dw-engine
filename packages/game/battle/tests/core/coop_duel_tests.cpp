#include <doctest/doctest.h>

#include <algorithm>
#include <cstdint>
#include <vector>

#include "../fixture.hpp"

using namespace battle_test;

namespace {

BattleSetup friendlyDuel(CombatStats first, CombatStats second, std::int32_t seconds = 90) {
  BattleSetup setup = duel(first, second, {"punch", "shot"}, {"punch", "shot"});
  setup.kind = BattleKind::Versus;
  setup.timeLimit = seconds;
  setup.versus = VersusSetup{.rivalDiscipline = 40, .duel = true};
  return setup;
}

bool hasFlee(const std::vector<Command>& menu) {
  return std::ranges::contains(menu, Command::Flee);
}

} // namespace

TEST_CASE("a friendly duel keeps the normal menus, Run included, on both sides") {
  Battle battle = startBattle(friendlyDuel(evenStats(900, 300), evenStats(900, 300)), 1);
  CHECK(hasFlee(battle.menuOf(PartnerId)));
  CHECK(hasFlee(battle.menuOf(RivalId)));
  BattleSetup versus = friendlyDuel(evenStats(900, 300), evenStats(900, 300));
  versus.versus->duel = false;
  Battle match = startBattle(versus, 1);
  CHECK_FALSE(hasFlee(match.menuOf(PartnerId)));
}

TEST_CASE("a duelist's Run gives the duel up: the other side wins at once") {
  Battle rivalGivesUp = startBattle(friendlyDuel(evenStats(900, 300), evenStats(900, 300)), 2);
  REQUIRE(rivalGivesUp.command(Command::Flee, RivalId));
  REQUIRE(rivalGivesUp.finished());
  CHECK(resultOf(rivalGivesUp).outcome == Outcome::Victory);
  CHECK_FALSE(resultOf(rivalGivesUp).draw);

  Battle partnerGivesUp = startBattle(friendlyDuel(evenStats(900, 300), evenStats(900, 300)), 2);
  REQUIRE(partnerGivesUp.command(Command::Flee, PartnerId));
  REQUIRE(partnerGivesUp.finished());
  CHECK(resultOf(partnerGivesUp).outcome == Outcome::Defeat);
}

TEST_CASE("a duel's clock judges by the share of HP left, not the damage taken") {
  // The partner starts at a third of its HP: by damage taken it would not lose, by share it does.
  BattleSetup setup = friendlyDuel(evenStats(900, 1), evenStats(3000, 1), 1);
  setup.partner.hp = 300;
  setup.partner.stats.defense = 999;
  setup.enemies.front().stats.defense = 999;
  Battle battle = startBattle(setup, 3);
  runToEnd(battle, 400);
  REQUIRE(battle.finished());
  CHECK(resultOf(battle).timeUp);
  CHECK(resultOf(battle).outcome == Outcome::Defeat);
}

TEST_CASE("a duel's knockout ends it with no rewards and no consequences") {
  Battle battle = startBattle(friendlyDuel(evenStats(900, 300), evenStats(60, 20)), 7);
  runToEnd(battle);
  const BattleResult& result = resultOf(battle);
  CHECK(result.kind == BattleKind::Versus);
  CHECK(result.outcome == Outcome::Victory);
  CHECK(result.bits == 0);
  CHECK(result.statGains == StatValues{});
  CHECK(result.care.battles == 0);
  CHECK(result.livesLost == 0);
  CHECK(result.lifetimeHoursLost == 0);
}
