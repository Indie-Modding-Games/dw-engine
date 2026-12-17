#include <Battle.hpp>

#include <doctest/doctest.h>

#include <cstdint>

#include "coop/battle_view/CoopBattleView.hpp"
#include "packages/game/battle/tests/fixture.hpp"

namespace {

using dwe::game::battle::BattleSetup;

constexpr std::uint8_t GuestOwner = 2;

BattleSetup withAlly(BattleSetup setup) {
  battle_test::addCoopAlly(setup, battle_test::evenStats(400, 100), GuestOwner);
  return setup;
}

} // namespace

TEST_CASE("an ally whose player left the battle runs off and the battle goes on without it") {
  using namespace battle_test;
  Battle battle = startBattle(withAlly(duel(evenStats(400, 100), evenStats(400, 100))), 5);
  const FighterId ally = battle.state().allies.front().id;
  REQUIRE(battle.openBag(ally));
  dwe::app::withdrawCoopAlly(battle, ally);
  CHECK_FALSE(battle.bagOpen(ally));
  CHECK_FALSE(battle.command(Command::Attack, ally));
  while (!battle.finished() && !battle.state().fighters[ally].gone() &&
         battle.state().frame < 20000) {
    battle.step();
  }
  REQUIRE_FALSE(battle.finished());
  CHECK(battle.state().fighters[ally].departure == Departure::Fled);
  battle.defeatEnemies();
  runToEnd(battle);
  REQUIRE(battle.allyResults().size() == 1);
  CHECK(battle.allyResults().front().result.departure == Departure::Fled);
  CHECK(resultOf(battle).outcome == Outcome::Victory);
}

TEST_CASE("a story battle's ally whose player left fights on its own call") {
  using namespace battle_test;
  BattleSetup setup = withAlly(duel(evenStats(400, 100), evenStats(400, 100)));
  setup.scripted = true;
  Battle battle = startBattle(std::move(setup), 5);
  const FighterId ally = battle.state().allies.front().id;
  dwe::app::withdrawCoopAlly(battle, ally);
  CHECK(battle.state().allyOf(ally)->released);
  CHECK_FALSE(battle.state().fleeFramesOf(ally).has_value());
}
