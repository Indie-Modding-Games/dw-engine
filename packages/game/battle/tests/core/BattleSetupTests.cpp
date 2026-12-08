#include <BattleBoostedMoves.hpp>
#include <BattleJoining.hpp>
#include <BattleSimulation.hpp>
#include <BattleTextKeys.hpp>
#include <HitParticles.hpp>

#include <doctest/doctest.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <map>
#include <optional>
#include <ostream>
#include <string>
#include <utility>
#include <vector>

#include "../bench.hpp"
#include "../fixture.hpp"
#include "classic/classic.hpp"
#include "core/aftermath.hpp"
#include "mechanics/animation/animation.hpp"
#include "mechanics/attacks/attacks.hpp"
#include "mechanics/decisions/usability.hpp"
#include "mechanics/movement/movement.hpp"
#include "mechanics/player/player.hpp"
#include "mechanics/status/status.hpp"

using namespace battle_test;

namespace {

BoostedMoveRules boostRules() {
  return {.powerPercent = 125, .mpCostPercent = 75, .species = {}};
}

// A duel over `moves` whose partner's punch is `variant`.
dwe::core::Result<Battle> withPunchAs(const MoveCatalog& moves, MoveRef variant) {
  BattleSetup setup = duel(evenStats(500, 100), evenStats(500, 100));
  setup.partner.moveVariants.emplace("punch", variant);
  return Battle::start(std::move(setup), originalRules(), moves, originalStrategies(), 1);
}

} // namespace

TEST_CASE("a battle needs one to three enemies and valid slots") {
  BattleSetup none = duel(evenStats(100, 100), evenStats(100, 100));
  none.enemies.clear();
  CHECK_FALSE(Battle::start(none, originalRules(), testCatalog(), originalStrategies(), 1));

  BattleSetup finisherFirst = duel(evenStats(100, 100), evenStats(100, 100), {"big_finish"});
  CHECK(
      errorOf(Battle::start(finisherFirst, originalRules(), testCatalog(), originalStrategies(), 1))
          .find("finisher") != std::string::npos);
  // A finisher in a technique's slot: since the fourth technique's (BattleCombatant.hpp) the
  // finisher's own slot is the fifth, and no technique's slot may hold it.
  BattleSetup finisherInSlot =
      duel(evenStats(100, 100), evenStats(100, 100), {"punch", "", "", "big_finish"});
  CHECK(errorOf(
            Battle::start(finisherInSlot, originalRules(), testCatalog(), originalStrategies(), 1))
            .find("finisher") != std::string::npos);
  // The same hold the other way round: the finisher's own slot takes a technique from nobody.
  BattleSetup techniqueLast =
      duel(evenStats(100, 100), evenStats(100, 100), {"punch", "", "", "", "shot"});
  CHECK_FALSE(
      Battle::start(techniqueLast, originalRules(), testCatalog(), originalStrategies(), 1));
  BattleSetup unknown = duel(evenStats(100, 100), evenStats(100, 100), {"nothing"});
  CHECK_FALSE(Battle::start(unknown, originalRules(), testCatalog(), originalStrategies(), 1));
}

TEST_CASE("the fighters start with the setup's values: reserve, buff uses, finisher goal") {
  Battle battle = startBattle(duel(evenStats(100, 450), evenStats(100, 250)), 1);
  const Fighter& partner = battle.state().partner();
  CHECK(partner.speedReserve == 100);
  CHECK(partner.buffsLeft == 4);
  CHECK(partner.buffPriority == (450 / 10) + 5);
  CHECK(partner.finisherGoal == 3000 - 450);
  CHECK(battle.state().fighters.at(1).buffsLeft == (250 / 100) + 1);
  CHECK(battle.state().frame == 1);
}

TEST_CASE("a partner's move variant replaces the table's move for it alone") {
  MoveCatalog moves = testCatalog();
  const MoveRef punch = refOf(moves, "punch");
  const MoveRef variant = moves.addVariant(punch, 240, 1);
  CHECK(variant != punch);
  CHECK(moves.at(variant).id == "punch");
  CHECK(moves.at(variant).power == 240);
  CHECK(moves.at(variant).iframes == 1);
  CHECK_FALSE(moves.at(variant).learnable);
  // The table's move keeps its values and its id still finds it.
  CHECK(moves.at(punch).power == 30);
  CHECK(refOf(moves, "punch") == punch);

  auto battle = withPunchAs(moves, variant);
  REQUIRE_MESSAGE(battle, errorOf(battle));
  CHECK(battle->state().partner().moves.at(0) == variant);
  CHECK(battle->state().fighters.at(1).moves.at(0) == punch);
}

TEST_CASE("a boosted technique: power rounded down, MP cost rounded up and never free") {
  const BoostedMoveRules rules = boostRules();
  CHECK(boostedPower(rules, 30) == 37);
  CHECK(boostedPower(rules, 40) == 50);
  CHECK(boostedPower(rules, 3) == 3);
  CHECK(boostedPower(rules, 0) == 0);
  CHECK(boostedMpCost(rules, 15) == 12);
  CHECK(boostedMpCost(rules, 4) == 3);
  CHECK(boostedMpCost(rules, 1) == 1);
  CHECK(boostedMpCost(rules, 0) == 0);
  const BoostedMoveRules free{.powerPercent = 100, .mpCostPercent = 1, .species = {}};
  CHECK(boostedMpCost(free, 30) == 1);

  MoveCatalog moves = testCatalog();
  const MoveRef punch = refOf(moves, "punch");
  const MoveRef boosted = moves.addBoosted(punch, rules);
  CHECK(moves.at(boosted).id == "punch");
  CHECK(moves.at(boosted).boosted);
  CHECK(moves.at(boosted).power == 37);
  CHECK(moves.at(boosted).mpCost == 12);
  CHECK_FALSE(moves.at(boosted).learnable);
  CHECK_FALSE(moves.at(punch).boosted);
  CHECK(moves.at(punch).power == 30);
  CHECK(moves.at(punch).mpCost == 15);
  CHECK(moves.at(moves.addBoosted(refOf(moves, "counter"), rules)).mpCost == 0);
}

TEST_CASE("a boosted technique hits harder and costs less for the partner alone") {
  MoveCatalog moves = testCatalog();
  const MoveRef punch = refOf(moves, "punch");
  const MoveRef boosted = moves.addBoosted(punch, boostRules());
  Bench plain{duel(evenStats(500, 200), evenStats(500, 200))};
  Bench strong{duel(evenStats(500, 200), evenStats(500, 200))};
  BattleContext plainContext = plain.context();
  BattleContext strongContext = strong.context();
  strongContext.moves = &moves;
  // Same seed, same rolls: affinity 30 * power / 30, then the same 90 to 110 percent roll.
  for (int roll = 0; roll < 20; ++roll) {
    const std::int32_t base =
        plain.strategies.damage->damage(plainContext.view(), PartnerId, 1, punch);
    const std::int32_t more =
        strong.strategies.damage->damage(strongContext.view(), PartnerId, 1, boosted);
    CHECK(more > base);
    CHECK(std::abs((more * 30 / 37) - base) <= 1);
  }

  auto battle = withPunchAs(moves, boosted);
  REQUIRE_MESSAGE(battle, errorOf(battle));
  CHECK(battle->state().partner().moves.at(0) == boosted);
  CHECK(battle->state().fighters.at(1).moves.at(0) == punch);
  CHECK(battle->partnerMoveCost(0, PartnerId) == partnerMpCost(originalRules(), 12, 100, false));
  Battle unboosted = startBattle(duel(evenStats(500, 100), evenStats(500, 100)), 1);
  CHECK(unboosted.partnerMoveCost(0, PartnerId) == partnerMpCost(originalRules(), 15, 100, false));
}

TEST_CASE("a sick partner loses a fifth of its offense, defense, speed and brain") {
  BattleSetup setup = duel(evenStats(100, 100), evenStats(100, 100));
  setup.condition.sick = true;
  Battle battle = startBattle(setup, 1);
  const FighterStats& stats = battle.state().partner().stats;
  CHECK(stats.offense == 80);
  CHECK(stats.defense == 80);
  CHECK(stats.speed == 80);
  CHECK(stats.brain == 80);
  CHECK(stats.maxHp == 100);
}

TEST_CASE("the menu grows with brain, and a story battle has no flee") {
  BattleSetup low = duel(evenStats(100, 50), evenStats(100, 50));
  CHECK(startBattle(low, 1).menu() ==
        std::vector{Command::Finisher, Command::Flee, Command::YourCall});
  BattleSetup smart = duel(evenStats(100, 600), evenStats(100, 50), {"punch", "shot", ""});
  CHECK(startBattle(smart, 1).menu() ==
        std::vector{Command::Finisher, Command::Flee, Command::Change, Command::Defend,
                    Command::Distance, Command::Moderate, Command::Attack, Command::Technique2,
                    Command::Technique1, Command::YourCall});
  // Equipped techniques open no command below brain 500: measured in the original at brain 70,
  // three commands (finisher, flee, your call) with a technique equipped.
  BattleSetup belowTechniques =
      duel(evenStats(100, 499), evenStats(100, 50), {"punch", "shot", ""});
  const std::vector<Command> belowMenu = startBattle(belowTechniques, 1).menu();
  CHECK(std::ranges::find(belowMenu, Command::Technique1) == belowMenu.end());
  CHECK(std::ranges::find(belowMenu, Command::Technique2) == belowMenu.end());
  smart.scripted = true;
  const std::vector<Command> scripted = startBattle(smart, 1).menu();
  CHECK(std::ranges::find(scripted, Command::Flee) == scripted.end());
}

TEST_CASE("commands outside the menu, in a battle without the tamer or after the end are refused") {
  Battle battle = startBattle(duel(evenStats(100, 50), evenStats(100, 50)), 1);
  CHECK_FALSE(battle.command(Command::Attack));
  CHECK(errorOf(battle.command(Command::Finisher)).find("gauge") != std::string::npos);
  CHECK(battle.command(Command::YourCall));

  BattleSetup tamerless = duel(evenStats(100, 50), evenStats(100, 50));
  tamerless.tamerless = true;
  Battle alone = startBattle(tamerless, 1);
  CHECK_FALSE(alone.command(Command::YourCall));
}
