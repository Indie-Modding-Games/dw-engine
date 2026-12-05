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

TEST_CASE("the speed reserve grows every other frame by speed/100+1 up to 100") {
  Bench bench{duel(evenStats(100, 250), evenStats(100, 100))};
  bench.fighter(PartnerId).speedReserve = 10;
  bench.state.frame = 2;
  BattleContext context = bench.context();
  tickPartnerAi(context);
  CHECK(bench.fighter(PartnerId).speedReserve == 13);
}

TEST_CASE("the MP check and the payment round the same way") {
  const BattleRules& rules = originalRules();
  CHECK(partnerMpCost(rules, 15, 999, true) == 17);
  CHECK(partnerMpCost(rules, 15, 100, false) == 15);
}

TEST_CASE("a move is usable with the MP for it, a target when it needs one and buff uses left") {
  Bench bench{
      duel(evenStats(100, 100), evenStats(100, 100), {"punch", "muscle_charge", "counter"})};
  const BattleView view = bench.context().view();
  bench.fighter(PartnerId).target = 1;
  CHECK(moveUsable(view, PartnerId, 0));
  CHECK_FALSE(moveUsable(view, PartnerId, 2));
  bench.fighter(PartnerId).buffsLeft = 0;
  CHECK_FALSE(moveUsable(view, PartnerId, 1));
  bench.fighter(PartnerId).mp = 1;
  CHECK_FALSE(moveUsable(view, PartnerId, 0));
}

TEST_CASE("the damage formula: affinity, power, the stat difference and a 90 to 110 percent roll") {
  Bench bench{duel(evenStats(500, 200), evenStats(500, 200))};
  const MoveRef punch = Bench::move("punch");
  BattleContext context = bench.context();
  // Same offense and defense: the affinities of the three slots add up to 30 (10 for special 1
  // against special 1, 10 for each empty slot), * power 30 / 30 = 30, then the roll.
  for (int roll = 0; roll < 50; ++roll) {
    const std::int32_t damage =
        bench.strategies.damage->damage(context.view(), PartnerId, 1, punch);
    CHECK(damage >= 27);
    CHECK(damage <= 33);
  }
}

TEST_CASE("the hit chance: low levels always hit, a block stops all but a finisher") {
  Bench bench{duel(evenStats(500, 200), evenStats(500, 200))};
  BattleContext context = bench.context();
  const MoveRef punch = Bench::move("punch");
  bench.fighter(1).combatant.level = 1;
  CHECK(bench.strategies.damage->hitChance(context.view(), PartnerId, 1, punch).percent == 100);
  bench.fighter(1).combatant.level = 4;
  bench.fighter(1).blocking = true;
  CHECK(bench.strategies.damage->hitChance(context.view(), PartnerId, 1, punch).percent == 0);
  const HitChance finisher =
      bench.strategies.damage->hitChance(context.view(), PartnerId, 1, Bench::move("big_finish"));
  CHECK(finisher.percent == 100);
  CHECK(finisher.breaksBlock);
  bench.fighter(1).blocking = false;
  bench.fighter(1).stats.speed = 999;
  CHECK(bench.strategies.damage->hitChance(context.view(), PartnerId, 1, punch).percent < 100);
}

namespace {

// One battle frame of the hits, in the loop's order (BTL_tickAttackHits takes the touches of the
// frame before, then the effects touch again): the events it brings.
BattleEvents hitFrame(Bench& bench) {
  bench.events.clear();
  BattleContext context = bench.context();
  tickAttackHits(context);
  tickAttacksInFlight(context);
  return bench.events;
}

std::int32_t countOf(const BattleEvents& events, EventKind kind) {
  return static_cast<std::int32_t>(std::ranges::count(events, kind, &BattleEvent::kind));
}

// A punch whose effect checks its line on attack frames 10 to 13 (Dynamite Kick's apply_line_hit),
// about to touch the enemy for the first time.
AttackInFlight kickOnEnemy(const Bench& bench) {
  return {.attacker = PartnerId,
          .defender = 1,
          .move = Bench::move("punch"),
          .origin = bench.state.fighters.at(PartnerId).position,
          .framesLeft = 0,
          .age = 10,
          .clip = std::nullopt,
          .hitPoint = std::nullopt,
          .touch = std::nullopt,
          .facingTarget = {},
          .aim = std::nullopt,
          .laterContacts = {11, 12, 13},
          .contacted = false,
          .committed = std::nullopt};
}

} // namespace

TEST_CASE("an effect that checks over several frames touches a fighter that blocked it again") {
  // battle_main.c: BTL_tickAttackHits: a block clears the fighter's isHit and holds it 3 frames, so
  // the next check of the same effect touches it again. In the original's sweep (the enemy's block
  // flag cleared every frame) Dynamite Kick blocked at its first contact for 97 and hit at the
  // next for 446: 543 (measured 3 times, 2026-11-19).
  Bench bench{duel(evenStats(500, 200), evenStats(5000, 200))};
  bench.fighter(1).combatant.level = 4;
  bench.fighter(1).blocking = true;
  bench.state.inFlight.push_back(kickOnEnemy(bench));
  CHECK(countOf(hitFrame(bench), EventKind::AttackLanded) == 1);
  // The block takes the first touch and the effect touches again on the next frame.
  BattleEvents events = hitFrame(bench);
  CHECK(countOf(events, EventKind::AttackBlocked) == 1);
  CHECK(countOf(events, EventKind::AttackLanded) == 1);
  const std::int32_t chip = bench.fighter(1).pendingDamage;
  CHECK(chip > 0);
  // Still blocking within its 3 frames: blocked again, without damage, and held 3 more.
  CHECK(bench.fighter(1).invulnerableFrames == 3);
  bench.fighter(1).invulnerableFrames = 1;
  events = hitFrame(bench);
  CHECK(countOf(events, EventKind::AttackHit) == 0);
  CHECK(bench.fighter(1).invulnerableFrames == 3);
  CHECK(bench.fighter(1).pendingDamage == chip);
  // The sweep's guard down (nothing left to dodge with): the last contact hits in full.
  bench.fighter(1).blocking = false;
  bench.fighter(1).speedReserve = 0;
  events = hitFrame(bench);
  REQUIRE(countOf(events, EventKind::AttackHit) == 1);
  CHECK(bench.fighter(1).pendingDamage > chip * 3);
  CHECK(bench.state.inFlight.empty());
}

TEST_CASE("an effect's later contacts pass by a fighter still in its hit reaction") {
  // battle_effect.c: BTL_applyLineAttackHit skips a fighter whose isHit is set: after a hit the
  // effect's later checks find nobody, and no miss shows.
  Bench bench{duel(evenStats(500, 200), evenStats(5000, 200))};
  bench.fighter(1).combatant.level = 1;
  bench.state.inFlight.push_back(kickOnEnemy(bench));
  static_cast<void>(hitFrame(bench));
  BattleEvents events = hitFrame(bench);
  REQUIRE(countOf(events, EventKind::AttackHit) == 1);
  const std::int32_t damage = bench.fighter(1).pendingDamage;
  for (int frame = 0; frame < 3; ++frame) {
    events = hitFrame(bench);
    CHECK(countOf(events, EventKind::AttackLanded) == 0);
    CHECK(countOf(events, EventKind::AttackMissed) == 0);
  }
  CHECK(bench.fighter(1).pendingDamage == damage);
  CHECK(bench.state.inFlight.empty());
}

TEST_CASE("pending damage drains in the original's steps") {
  Bench bench{duel(evenStats(5000, 100), evenStats(500, 100))};
  bench.fighter(PartnerId).pendingDamage = 1100;
  BattleContext context = bench.context();
  drainPendingDamage(context);
  CHECK(bench.fighter(PartnerId).pendingDamage == 1100 - 900 - 80 - 6 - 1);
  CHECK(bench.fighter(PartnerId).hp == 5000 - 987);
}

TEST_CASE("a fighter hit or blocking loses its own shots still on their way") {
  std::int32_t checked = 0;
  for (const std::uint64_t seed : {1U, 2U, 3U, 4U, 5U, 6U, 7U, 8U}) {
    BattleSetup setup = duel(evenStats(400, 120), evenStats(400, 120), {"shot"}, {"shot"});
    setup.enemies.front().position = {.x = 0, .z = 650};
    Battle battle = startBattle(std::move(setup), seed);
    while (!battle.finished() && battle.state().frame < 3000) {
      const BattleEvents& frame = battle.step();
      for (const BattleEvent& event : frame) {
        if (event.kind != EventKind::AttackHit && event.kind != EventKind::AttackBlocked) {
          continue;
        }
        ++checked;
        // battle_main.c: BTL_tickAttackHits calls BTL_removeMoveEffect on the fighter it handles.
        CHECK(std::ranges::none_of(battle.state().inFlight, [&](const AttackInFlight& flying) {
          return flying.attacker == event.fighter;
        }));
      }
    }
  }
  CHECK(checked > 0);
}

// battle_tick.c: handleCommands only buffers the button: no input of the player cuts a hit short.
TEST_CASE("no command, finisher press or bag cuts the partner's hit reaction short") {
  const auto fresh = [] { return startBattle(duel(evenStats(500, 50), evenStats(500, 80)), 7); };
  Battle first = fresh();
  std::int64_t hitFrame = -1;
  while (!first.finished() && first.state().frame < 4000 && hitFrame < 0) {
    for (const BattleEvent& event : first.step()) {
      if (event.kind == EventKind::AttackHit && event.fighter == PartnerId) {
        hitFrame = first.state().frame;
      }
    }
  }
  REQUIRE(hitFrame > 0);
  enum class Press : std::uint8_t { Nothing, FinisherCharge, Bag };
  const auto reactionFrames = [&](std::optional<Command> command, Press press) {
    Battle battle = fresh();
    while (battle.state().frame < hitFrame) {
      battle.step();
    }
    std::int64_t frames = 0;
    while (battle.state().partner().knockedBack && frames < 500) {
      if (command) {
        (void)battle.command(*command);
      }
      if (press == Press::FinisherCharge) {
        battle.pressFinisherCharge();
      } else if (press == Press::Bag) {
        (void)battle.openBag();
        battle.closeBag();
      }
      battle.step();
      ++frames;
    }
    return frames;
  };
  const std::int64_t alone = reactionFrames(std::nullopt, Press::Nothing);
  CHECK(alone > 0);
  CHECK(reactionFrames(std::nullopt, Press::FinisherCharge) == alone);
  CHECK(reactionFrames(std::nullopt, Press::Bag) == alone);
  for (std::uint8_t command = 1; command <= static_cast<std::uint8_t>(Command::Finisher);
       ++command) {
    CAPTURE(command);
    CHECK(reactionFrames(static_cast<Command>(command), Press::Nothing) == alone);
  }
}
