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

TEST_CASE("a battle plays to a victory with rewards and care changes") {
  BattleSetup setup = duel(evenStats(400, 300), evenStats(40, 20));
  Battle battle = startBattle(setup, 7);
  const BattleEvents events = runToEnd(battle);
  REQUIRE(battle.finished());
  const BattleResult& result = resultOf(battle);
  CHECK(result.outcome == Outcome::Victory);
  CHECK(result.bits == 50);
  CHECK(result.care.happiness == 2);
  CHECK(result.care.battles == 1);
  CHECK(result.care.tiredness >= 5);
  CHECK(result.foodChange == -15);
  CHECK(result.elapsedMinutes == 20);
  CHECK(result.counters.attacks > 0);
  CHECK(hasEvent(events, EventKind::Fainted));
  CHECK(hasEvent(events, EventKind::BattleEnded));
  CHECK(result.kind == BattleKind::Normal);
  CHECK_FALSE(result.recruitJoined);
}

TEST_CASE(
    "the result hands back the battle's kind and the recruit that joins the city after a victory") {
  BattleSetup setup = duel(evenStats(400, 300), evenStats(40, 20));
  setup.kind = BattleKind::Arena;
  setup.recruitOnVictory = "foe";
  Battle won = startBattle(setup, 7);
  runToEnd(won);
  REQUIRE(resultOf(won).outcome == Outcome::Victory);
  CHECK(resultOf(won).kind == BattleKind::Arena);
  CHECK(resultOf(won).recruitJoined == std::optional<std::string>{"foe"});
  Battle fled = startBattle(setup, 7);
  REQUIRE(fled.command(Command::Flee));
  runToEnd(fled);
  CHECK_FALSE(resultOf(fled).recruitJoined);
}

TEST_CASE("a partner that falls loses the battle when the countdown ends, unless revived") {
  BattleSetup setup = duel(evenStats(30, 20), evenStats(500, 400));
  Battle battle = startBattle(setup, 9);
  while (!battle.state().partner().fainted && battle.state().frame < 20000) {
    battle.step();
  }
  REQUIRE(battle.state().partner().fainted);
  CHECK(battle.revivePartner(10));
  CHECK_FALSE(battle.state().partner().fainted);
  runToEnd(battle);
  REQUIRE(battle.finished());
  CHECK(resultOf(battle).outcome == Outcome::Defeat);
  CHECK(resultOf(battle).livesLost == 1);
  CHECK(resultOf(battle).care.happiness == -30);
}

namespace {

// A battle whose enemies are beaten at once, with the partner's last HP drain on the frame before
// their fall ends it: at `hp` HP it is hit for `hp`, less `spared`.
BattleResult partnerHitAsTheEnemyFalls(std::int32_t hp, std::int32_t spared) {
  BattleSetup setup = duel(evenStats(400, 300), evenStats(40, 20));
  Battle probe = startBattle(setup, 7);
  probe.defeatEnemies();
  runToEnd(probe);
  REQUIRE(resultOf(probe).outcome == Outcome::Victory);
  const std::int64_t endFrame = probe.state().frame;
  setup.partner.hp = hp;
  Battle battle = startBattle(setup, 7);
  battle.defeatEnemies();
  while (battle.state().frame < endFrame - 1) {
    battle.step();
  }
  battle.defeatPartner();
  battle.restorePartner(spared, 0);
  runToEnd(battle);
  REQUIRE(battle.finished());
  return resultOf(battle);
}

} // namespace

// battle_main.c: BTL_handleVictorySequence ticks the battle frames before the end box, so the
// partner's HP bar drains the damage still on its way. Measured in the original: 300 pending as
// the victory starts take the partner from 727 HP to 427.
TEST_CASE("a hit landing with the last enemy's fall still costs the partner its HP") {
  const BattleResult won = partnerHitAsTheEnemyFalls(4, 1);
  CHECK(won.outcome == Outcome::Victory);
  CHECK(won.partnerHp == 1);
}

// battle_setup.c: BTL_isBattleFinished wins only while the partner's HP outlasts its damage buffer.
// Measured in the original (Agumon against Agumon, both buffers lethal on one frame): both faint,
// the countdown runs and the battle is lost; a buffer of HP - 1 wins with 1 HP left.
TEST_CASE(
    "a lethal hit landing with the last enemy's fall loses the battle, one short of it wins") {
  const BattleResult lethal = partnerHitAsTheEnemyFalls(1, 0);
  CHECK(lethal.outcome == Outcome::Defeat);
  CHECK(lethal.livesLost == 1);
  const BattleResult survives = partnerHitAsTheEnemyFalls(2, 1);
  CHECK(survives.outcome == Outcome::Victory);
  CHECK(survives.partnerHp == 1);
}

namespace {

// The first frame on which the enemy's shot at the partner is on its way; nothing within `limit`.
std::optional<std::int64_t> enemyShotFlying(Battle& battle, std::int64_t limit) {
  while (!battle.finished() && battle.state().frame < limit) {
    battle.step();
    if (std::ranges::any_of(battle.state().inFlight, [](const AttackInFlight& flying) {
          return flying.attacker == 1 && flying.defender == PartnerId;
        })) {
      return battle.state().frame;
    }
  }
  return std::nullopt;
}

bool enemyHitPartner(const BattleEvents& events) {
  return std::ranges::any_of(events, [](const BattleEvent& event) {
    return event.kind == EventKind::AttackHit && event.fighter == PartnerId && event.other == 1;
  });
}

} // namespace

// battle_main.c: BTL_tickAttackHits calls BTL_removeMoveEffect on the fighter a blow reaches, so
// the enemy felled by a hit loses the shot it had fired; nothing else stops it (the faint at
// battle_main.c:1651 leaves it be). The battle_win debug command's blow does the same: a shot still
// on its way when the last enemy falls does not knock the partner out and turn the win into a loss.
TEST_CASE("the blow that ends the fight stops the shot the enemy still had on its way") {
  constexpr std::int64_t Limit = 600;
  std::int32_t checked = 0;
  for (const std::uint64_t seed : {1U, 2U, 3U, 4U, 5U, 6U, 7U, 8U}) {
    BattleSetup setup = duel(evenStats(400, 120), evenStats(400, 120), {"punch"}, {"shot"});
    setup.enemies.front().position = {.x = 0, .z = 650};
    setup.partner.hp = 1;
    // Unhindered, the shot lands and the partner falls with it.
    Battle control = startBattle(setup, seed);
    const std::optional<std::int64_t> flying = enemyShotFlying(control, Limit);
    if (!flying || !enemyHitPartner(runToEnd(control))) {
      continue;
    }
    REQUIRE(resultOf(control).outcome == Outcome::Defeat);
    ++checked;
    Battle battle = startBattle(setup, seed);
    REQUIRE(enemyShotFlying(battle, Limit) == flying);
    battle.defeatEnemies();
    CHECK(std::ranges::none_of(battle.state().inFlight,
                               [](const AttackInFlight& shot) { return shot.attacker == 1; }));
    const BattleEvents rest = runToEnd(battle);
    CHECK_FALSE(enemyHitPartner(rest));
    REQUIRE(battle.finished());
    CHECK(resultOf(battle).outcome == Outcome::Victory);
    CHECK(resultOf(battle).partnerHp == 1);
  }
  CHECK(checked > 0);
}

TEST_CASE("a lost battle leaves the partner's HP at 0 and its MP as the fight left them") {
  // A lost battle goes on at MAPHEAD section 0x4DE and the death map's section 0x48 (dg 212),
  // which tells a defeat from a sickness by the current HP being 0 and gives HP and MP back itself.
  Battle battle = startBattle(duel(evenStats(30, 20), evenStats(500, 400)), 9);
  runToEnd(battle);
  REQUIRE(resultOf(battle).outcome == Outcome::Defeat);
  const BattleResult& result = resultOf(battle);
  CHECK(result.partnerHp == 0);
  CHECK(result.partnerMp == battle.state().partner().mp);
}

TEST_CASE("fleeing ends the battle after the flee frames") {
  Battle battle = startBattle(duel(evenStats(300, 100), evenStats(300, 100)), 2);
  REQUIRE(battle.command(Command::Flee));
  std::int64_t steps = 0;
  while (!battle.finished()) {
    battle.step();
    ++steps;
  }
  CHECK(resultOf(battle).outcome == Outcome::Fled);
  CHECK(steps == 42);
  CHECK(resultOf(battle).care.happiness == -10);
}

TEST_CASE("a partner called back takes no other command, the finisher included, and wins no bits") {
  // battle_tick.c: handleCommands returns before reading the buttons while currentCommand is 1.
  BattleSetup setup =
      duel(evenStats(2000, 300), evenStats(2000, 100), {"punch", "", "", "big_finish"});
  Battle battle = startBattle(setup, 11);
  while (battle.state().partner().finisherProgress < battle.state().partner().finisherGoal &&
         battle.state().frame < 5000) {
    battle.step();
  }
  REQUIRE(battle.state().partner().finisherProgress == battle.state().partner().finisherGoal);
  REQUIRE(battle.command(Command::Flee));
  battle.step();
  CHECK_FALSE(battle.command(Command::Finisher));
  CHECK_FALSE(battle.command(Command::YourCall));
  CHECK_FALSE(battle.command(Command::Flee));
  CHECK_FALSE(battle.openBag());
  std::int64_t steps = 1;
  while (!battle.finished() && steps < 400) {
    CHECK(battle.state().commands.current == Command::Flee);
    CHECK_FALSE(battle.state().frozenByFinisher());
    battle.step();
    ++steps;
  }
  REQUIRE(battle.finished());
  // The flee frames still end it on time, with nothing gained: BTL_deinitializeCombat skips
  // BTL_handleVictorySequence (no bits, no drops, no stats) when the command is 1.
  CHECK(steps == 42);
  const BattleResult& fled = resultOf(battle);
  CHECK(fled.outcome == Outcome::Fled);
  CHECK(fled.bits == 0);
  CHECK(fled.drops.empty());
  CHECK(std::ranges::all_of(fled.statGains, [](std::int32_t gain) { return gain == 0; }));
}

TEST_CASE(
    "fleeing costs happiness and discipline and tires more; a battle that ends without MP tires 10 more") {
  // tamer.c: startBattle (a flight); partner_impl.c: handlePostBattleTiredness: +5, and with the MP
  // under 80 % spent × 10 / max (the original divided first, so only an empty MP added anything).
  const auto fleeWithMp = [](std::int32_t mp, const BattleRules& rules) {
    BattleSetup setup = duel(evenStats(300, 100), evenStats(300, 100));
    setup.partner.mp = mp;
    Battle battle = startBattle(setup, 2, rules);
    REQUIRE(battle.command(Command::Flee));
    runToEnd(battle);
    REQUIRE(resultOf(battle).outcome == Outcome::Fled);
    return resultOf(battle);
  };
  const BattleResult fled = fleeWithMp(500, originalRules());
  CHECK(fled.care.happiness == -10);
  CHECK(fled.care.discipline == -6);
  CHECK(fled.care.tiredness == 2 + 5);
  CHECK(fled.foodChange == -15);
  CHECK(fleeWithMp(0, originalRules()).care.tiredness == 2 + 5 + 10);
  CHECK(fleeWithMp(250, originalRules()).care.tiredness == 2 + 5 + 5);
}

TEST_CASE("the same seed replays the same battle, event by event") {
  const BattleSetup setup = duel(evenStats(300, 150), evenStats(300, 150),
                                 {"punch", "shot", "poison_bite"}, {"punch", "shot", "dizzy_ray"});
  Battle first = startBattle(setup, 1234);
  Battle second = startBattle(setup, 1234);
  const BattleEvents a = runToEnd(first);
  const BattleEvents b = runToEnd(second);
  REQUIRE(a.size() == b.size());
  for (std::size_t index = 0; index < a.size(); ++index) {
    CHECK(a[index].kind == b[index].kind);
    CHECK(a[index].fighter == b[index].fighter);
    CHECK(a[index].amount == b[index].amount);
  }
  CHECK(resultOf(first).frames == resultOf(second).frames);
  CHECK(resultOf(first).partnerHp == resultOf(second).partnerHp);
}

TEST_CASE("with the original's rolls the first decisions are the original's: the partner waits") {
  // The Native Forest fight in the original: the generator's state as the fight began was
  // 0x5CF299CB; the partner's first roll (63 of 65) fell on an empty slot, so it waited 0x50 frames
  // (battle_main.c: BTL_selectPartnerMove) and first attacked 4 s in, while the enemy chose its
  // move on the first frame.
  const BattleSetup setup = duel(evenStats(800, 70), evenStats(400, 30), {"shot"}, {"punch"});
  Battle original = startBattle(setup, 1);
  original.useOriginalRolls(0x5CF299CBU);
  const BattleEvents& first = original.step();
  const Fighter& partner = original.state().partner();
  CHECK(partner.chargingUp);
  CHECK(partner.cooldown == originalRules().pacing.noMoveFrames);
  CHECK_FALSE(partner.queuedMove.has_value());
  CHECK(std::ranges::any_of(first, [](const BattleEvent& event) {
    return event.kind == EventKind::MoveQueued && event.fighter == 1;
  }));
  // The wait ends on frame 80, as in the original (it chose again on frame 81).
  std::int64_t waited = 1;
  while (original.state().partner().chargingUp && original.state().frame < 200) {
    waited = original.state().frame;
    original.step();
  }
  CHECK(waited == originalRules().pacing.noMoveFrames);
}

TEST_CASE("advance runs the frames real time holds at 20 a second") {
  Battle battle = startBattle(duel(evenStats(300, 100), evenStats(300, 100)), 4);
  battle.advance(0.2);
  CHECK(battle.state().frame == 5);
  battle.advance(0.025);
  battle.advance(0.025);
  CHECK(battle.state().frame == 6);
  // A long frame (a breakpoint) runs as a quarter of a second at most.
  battle.advance(10.0);
  CHECK(battle.state().frame == 11);
}
