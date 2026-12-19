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

// A duel whose enemy was just hit by a squash.
Bench squashedEnemy() {
  Bench bench{duel(evenStats(1000, 100), evenStats(500, 100))};
  BattleContext context = bench.context();
  applyMoveStatus(context, 1, Bench::move("squash"));
  return bench;
}

// The partner's finisher, its gauge full, commanded until its aura starts.
void startFinisher(Battle& battle) {
  REQUIRE(battle.command(Command::Finisher));
  bool started = false;
  for (int frame = 0; frame < 400 && !started; ++frame) {
    started = hasEvent(battle.step(), EventKind::FinisherStarted);
  }
  REQUIRE(started);
}

} // namespace

TEST_CASE("poison takes 1 to 3 percent of the maximum HP every 100 frames") {
  Bench bench{duel(evenStats(1000, 100), evenStats(500, 100))};
  BattleContext context = bench.context();
  applyMoveStatus(context, PartnerId, Bench::move("poison_bite"));
  REQUIRE(bench.fighter(PartnerId).status.poisoned);
  CHECK(bench.state.counters.statusesTaken == 1);
  for (int frame = 0; frame < 100; ++frame) {
    tickStatusEffects(context);
  }
  CHECK(bench.fighter(PartnerId).pendingDamage >= 10);
  CHECK(bench.fighter(PartnerId).pendingDamage <= 30);
  CHECK(hasEvent(bench.events, EventKind::PoisonDamage));
}

// battle_main.c: BTL_tickStatusEffects: each poison tick rolls randomLimit(3) + 1 percent of the
// maximum HP, adds it to the damage on its way, shows it over the fighter in the poison's colour
// (addEntityText(entity, i, 0xc, dmg, 0)) and, for an enemy, shows its HP bar again. Measured in
// the original (2026-11-04): 12 over a 400 HP enemy, 24 over the 800 HP partner, no sound.
TEST_CASE("a poison tick shows the HP it takes over the fighter and brings back the enemy's bar") {
  Bench bench{duel(evenStats(1000, 100), evenStats(500, 100))};
  BattleContext context = bench.context();
  Fighter& enemy = bench.fighter(1);
  enemy.status.poisoned = true;
  enemy.status.poisonFrames = 1;
  enemy.hpBarFrames = context.rules->hud.enemyHpBarFrames;
  dwe::ruleset::Random expected = bench.random;
  const std::int32_t damage = 500 * (expected.below(3) + 1) / 100;
  tickStatusEffects(context);
  CHECK(bench.random.state() == expected.state());
  CHECK(enemy.pendingDamage == damage);
  CHECK(enemy.status.poisonFrames == context.rules->status.poisonEveryFrames);
  const auto ticks = std::ranges::count_if(bench.events, [&](const BattleEvent& event) {
    return event.kind == EventKind::PoisonDamage && event.fighter == 1 && event.amount == damage;
  });
  CHECK(ticks == 1);
  tickHpBars(context);
  CHECK(enemy.hpBarFrames < context.rules->hud.enemyHpBarFrames);
}

TEST_CASE("stun and confusion last their rolled frames, and a protected fighter gets none") {
  Bench bench{duel(evenStats(1000, 100), evenStats(500, 100))};
  BattleContext context = bench.context();
  applyMoveStatus(context, 1, Bench::move("stun_slap"));
  const std::int32_t stun = bench.fighter(1).status.stunFrames;
  CHECK(stun >= 200);
  CHECK(stun <= 240);
  for (int frame = 0; frame < stun; ++frame) {
    tickStatusEffects(context);
  }
  CHECK_FALSE(bench.fighter(1).status.stunned);

  applyMoveStatus(context, 1, Bench::move("dizzy_ray"));
  CHECK(bench.fighter(1).status.confusionFrames >= 200);
  CHECK(bench.fighter(1).status.confusionFrames <= 300);
  cureStatus(context, 1);
  CHECK_FALSE(bench.fighter(1).status.confused);

  bench.fighter(1).status.protectedFromStatus = true;
  applyMoveStatus(context, 1, Bench::move("poison_bite"));
  CHECK_FALSE(bench.fighter(1).status.poisoned);
}

TEST_CASE("flattening squashes, flattens for 224 to 304 frames and squashes back") {
  Bench bench = squashedEnemy();
  BattleContext context = bench.context();
  Fighter& enemy = bench.fighter(1);
  CHECK(enemy.status.flatFrames == -1);
  enemy.status.flatFrames = 65;
  for (int frame = 0; frame < 65; ++frame) {
    tickStatusEffects(context);
  }
  REQUIRE(enemy.status.flattened);
  CHECK(enemy.status.flatFrames >= 224);
  CHECK(enemy.status.flatFrames <= 304);
  const std::int32_t left = enemy.status.flatFrames;
  for (int frame = 0; frame < left; ++frame) {
    tickStatusEffects(context);
  }
  CHECK_FALSE(enemy.status.flattened);
  CHECK(enemy.moveRange == 0);
}

TEST_CASE("the flattening's squash scales the body and swaps it for the paper sprite") {
  // battle_main.c: BTL_applyFlattenScale: 4096ths of the body, angles in 4096ths of a turn.
  CHECK_FALSE(flattenScale(0x40).has_value());
  CHECK_FALSE(flattenScale(-1).has_value());
  const auto first = flattenScale(0x3F); // stretch at angle 16
  REQUIRE(first.has_value());
  CHECK(first->up == doctest::Approx(1.0F + std::sin(16.0F * 2.0F * 3.14159265F / 4096.0F)));
  const auto squashed = flattenScale(0x2F); // squash at angle 16
  REQUIRE(squashed.has_value());
  CHECK(squashed->across > 1.0F);
  CHECK(squashed->up < 1.0F);
  CHECK(flattenScale(5)->up == doctest::Approx(0.5F));
  CHECK(flattenScale(4)->up == doctest::Approx(0.0F));
  CHECK(flattenScale(3)->across == doctest::Approx(0.25F));
  CHECK(flattenScale(0)->up == doctest::Approx(1.0F));

  Bench bench = squashedEnemy();
  BattleContext context = bench.context();
  Fighter& enemy = bench.fighter(1);
  enemy.status.flatFrames = 65;
  bool sawSprite = false;
  for (int frame = 0; frame < 65; ++frame) {
    tickStatusEffects(context);
    updateShownClips(context);
    if (enemy.status.flatFrames == 4) {
      CHECK(enemy.shown.flat.up == doctest::Approx(0.0F));
      CHECK_FALSE(enemy.shown.flat.sprite.has_value());
    }
    if (enemy.status.flatFrames == 3) {
      sawSprite = enemy.shown.flat.sprite.has_value();
    }
  }
  CHECK(sawSprite);
  REQUIRE(enemy.status.flattened);
  // renderFlatDigimon: the walking frames take turns every tenth frame.
  const std::optional<FlatSprite> walking = enemy.shown.flat.sprite;
  REQUIRE(walking.has_value());
  CHECK((*walking == FlatSprite::Walk || *walking == FlatSprite::WalkAlt));
  int turns = 0;
  for (int frame = 0; frame < 20; ++frame) {
    const std::optional<FlatSprite> before = enemy.shown.flat.sprite;
    tickStatusEffects(context);
    updateShownClips(context);
    turns += before != enemy.shown.flat.sprite ? 1 : 0;
  }
  CHECK(turns == 2);
  const std::int32_t left = enemy.status.flatFrames;
  for (int frame = 0; frame < left; ++frame) {
    tickStatusEffects(context);
    updateShownClips(context);
  }
  CHECK_FALSE(enemy.shown.flat.sprite.has_value());
  CHECK(enemy.shown.flat.up == doctest::Approx(1.0F));
}

TEST_CASE("a fighter back up from a squash takes its own stance, not the weak one") {
  Bench bench{duel(evenStats(1000, 100), evenStats(1000, 100))};
  BattleContext context = bench.context();
  Fighter& enemy = bench.fighter(1);
  enemy.pose = Pose::Squashed;
  updateShownClips(context);
  CHECK(enemy.shown.clip == WeakStanceClip);
  enemy.pose = Pose::Standing;
  updateShownClips(context);
  CHECK(enemy.shown.clip == StanceClip);
  enemy.pose = Pose::Stunned;
  updateShownClips(context);
  enemy.pose = Pose::Standing;
  updateShownClips(context);
  CHECK(enemy.shown.clip == WeakStanceClip);
}

TEST_CASE("support moves raise the caster's stats by their percentages") {
  BattleSetup setup = duel(evenStats(1000, 200), evenStats(1000, 100), {"muscle_charge"});
  Battle battle = startBattle(setup, 3);
  const BattleEvents events = runToEnd(battle, 400);
  CHECK(hasEvent(events, EventKind::Buffed));
  CHECK(battle.state().partner().stats.offense >= 260);
}

TEST_CASE("a support move aims at its user but leaves the user's target on its foe") {
  // battle_main.c: BTL_setupMoveExecution: a range 4 move sets BATTLE_TARGETED_DIGIMON to its user
  // and keeps fighter->targetId, so the shots after it go for the foe, not the user.
  Battle battle =
      startBattle(duel(evenStats(1000, 200), evenStats(1000, 100), {"muscle_charge", "shot"}), 3);
  std::optional<BattleEvent> buffStart;
  BattleEvents later;
  while (!battle.finished() && battle.state().frame < 4000) {
    for (const BattleEvent& event : battle.step()) {
      if (!buffStart && event.kind == EventKind::AttackStarted && event.fighter == PartnerId &&
          event.move == refOf(testCatalog(), "muscle_charge")) {
        buffStart = event;
        CHECK(battle.state().partner().target == std::optional<FighterId>{1});
      } else if (buffStart) {
        later.push_back(event);
      }
    }
  }
  REQUIRE(buffStart.has_value());
  CHECK(buffStart->other == std::optional<FighterId>{PartnerId});
  CHECK(hasEvent(later, EventKind::Buffed));
  const auto selfHit = [](const BattleEvent& event) {
    return event.kind == EventKind::AttackHit && event.fighter == PartnerId &&
           event.other == std::optional<FighterId>{PartnerId};
  };
  const auto foeHit = [](const BattleEvent& event) {
    return event.kind == EventKind::AttackHit && event.fighter == 1 &&
           event.other == std::optional<FighterId>{PartnerId};
  };
  CHECK_FALSE(std::ranges::any_of(later, selfHit));
  CHECK(std::ranges::any_of(later, foeHit));
}

TEST_CASE("a support move shows each stat it raises, by the raise before the cap") {
  CombatStats partner = evenStats(1000, 200);
  partner.offense = 990;
  partner.defense = 105;
  partner.speed = 210;
  Battle battle = startBattle(duel(partner, evenStats(1000, 100), {"war_cry"}), 3);
  std::vector<std::pair<EventKind, std::int32_t>> shown;
  for (int frame = 0; frame < 400 && shown.empty() && !battle.finished(); ++frame) {
    for (const BattleEvent& event : battle.step()) {
      if (event.fighter == PartnerId &&
          (event.kind == EventKind::OffenseRaised || event.kind == EventKind::DefenseRaised ||
           event.kind == EventKind::SpeedRaised)) {
        shown.emplace_back(event.kind, event.amount);
      }
    }
  }
  // battle_main.c: BTL_applyBuffMove, case 0x2a: offense / 10, defense * 5 / 100, speed / 10, in
  // that order; the offense stops at 999 but shows 99.
  CHECK(shown == std::vector<std::pair<EventKind, std::int32_t>>{{EventKind::OffenseRaised, 99},
                                                                 {EventKind::DefenseRaised, 5},
                                                                 {EventKind::SpeedRaised, 21}});
  CHECK(battle.state().partner().stats.offense == 999);
}

TEST_CASE("the finisher gauge fills, the command starts the aura and presses charge it") {
  Battle battle = finisherDuel();
  REQUIRE(battle.state().partner().finisherProgress == battle.state().partner().finisherGoal);
  startFinisher(battle);
  CHECK(battle.state().frozenByFinisher());
  for (int press = 0; press < 10; ++press) {
    battle.pressFinisherCharge();
    battle.step();
  }
  CHECK(battle.state().finisher.charge == 20);
}

TEST_CASE("the finisher's charge gauge goes with its aura, before the move starts") {
  Battle battle = finisherDuel();
  startFinisher(battle);
  // command_menu.c: BTL_initializeFinisherChargeup: 0x50 frames of presses, the frame the aura
  // starts among them; the original removes the gauge (measured: vblank 27785 to 28023) just
  // before BTL_setupMoveExecution (28028).
  int chargingFrames = 1;
  bool attackStarted = false;
  for (int frame = 0; frame < 200 && !attackStarted; ++frame) {
    attackStarted = hasEvent(battle.step(), EventKind::AttackStarted);
    if (battle.state().finisher.charging) {
      ++chargingFrames;
    }
  }
  REQUIRE(attackStarted);
  CHECK(chargingFrames == 80);
  CHECK_FALSE(battle.state().finisher.charging);
}

TEST_CASE("a counter needs no MP") {
  BattleSetup setup = duel(evenStats(2000, 100), evenStats(2000, 100), {"punch"}, {"counter"});
  setup.enemies.front().stats.speed = 999;
  setup.enemies.front().level = 5;
  setup.enemies.front().mp = 0;
  Battle poor = startBattle(setup, 5);
  CHECK(hasEvent(runToEnd(poor, 4000), EventKind::Countered));
}

TEST_CASE("the change command walks through the enemies") {
  BattleSetup setup = duel(evenStats(2000, 400), evenStats(2000, 100));
  setup.enemies.push_back(fighterWith("foe2", evenStats(2000, 100), {"punch"}, {.x = 600, .z = 0}));
  setup.enemies.push_back(
      fighterWith("foe3", evenStats(2000, 100), {"punch"}, {.x = -600, .z = 0}));
  Battle battle = startBattle(setup, 8);
  std::vector<std::optional<FighterId>> targets;
  for (int round = 0; round < 3; ++round) {
    REQUIRE(battle.command(Command::Change));
    battle.step();
    battle.step();
    targets.push_back(battle.state().partner().target);
  }
  CHECK(targets.at(0) != targets.at(1));
  CHECK(targets.at(1) != targets.at(2));
}
