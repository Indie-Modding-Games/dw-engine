// Species traits in battle (apps/docs/architecture/rulesets.md, «Traits»): one test per hook.
#include <Traits.hpp>

#include <doctest/doctest.h>

#include <cstdint>
#include <functional>
#include <string_view>
#include <vector>

#include "../bench.hpp"
#include "../fixture.hpp"
#include "HitDamage.hpp"
#include "classic/classic.hpp"
#include "mechanics/attacks/attacks.hpp"
#include "mechanics/decisions/usability.hpp"
#include "mechanics/status/status.hpp"

using namespace battle_test;
using dwe::ruleset::TraitEffects;
using dwe::ruleset::withPercent;

namespace {

Change partnerTraits(TraitEffects traits) {
  return [traits](Bench& bench) { bench.fighter(PartnerId).combatant.traits = traits; };
}

} // namespace

TEST_CASE("traits: a move's range picks its damage rise, and rises add up") {
  const std::int32_t punch = hitDamage("punch");
  CHECK(hitDamage("punch", partnerTraits({.meleeDamagePercent = 30})) == withPercent(punch, 30));
  CHECK(hitDamage("punch", partnerTraits({.rangedDamagePercent = 30})) == punch);
  const std::int32_t shot = hitDamage("shot");
  CHECK(hitDamage("shot", partnerTraits({.rangedDamagePercent = 50})) == withPercent(shot, 50));
  const std::int32_t blast = hitDamage("wide_blast");
  CHECK(hitDamage("wide_blast", partnerTraits({.areaDamagePercent = 20})) ==
        withPercent(blast, 20));
  const Change lowAndMelee = [](Bench& bench) {
    bench.fighter(PartnerId).combatant.traits = {
        .lowHp = {{.belowPercent = 50, .damagePercent = 30}}, .meleeDamagePercent = 30};
    bench.fighter(PartnerId).hp = 100;
  };
  CHECK(hitDamage("punch", lowAndMelee) == withPercent(punch, 60));
}

TEST_CASE("traits: the low HP rise counts only below its share of max HP") {
  const std::int32_t punch = hitDamage("punch");
  const TraitEffects low{.lowHp = {{.belowPercent = 25, .damagePercent = 40}}};
  CHECK(hitDamage("punch", partnerTraits(low)) == punch);
  CHECK(hitDamage("punch", [&](Bench& bench) {
          bench.fighter(PartnerId).combatant.traits = low;
          bench.fighter(PartnerId).hp = 100;
        }) == withPercent(punch, 40));
}

TEST_CASE("traits: Counter and finishers are never changed") {
  const std::int32_t counter = hitDamage("counter");
  CHECK(hitDamage("counter", partnerTraits({.meleeDamagePercent = 50})) == counter);
  const std::int32_t finisher = hitDamage("big_finish");
  CHECK(hitDamage("big_finish", partnerTraits({.meleeDamagePercent = 50})) == finisher);
}

TEST_CASE("traits: the first technique that hits carries the first-hit rise and spends it") {
  const std::int32_t punch = hitDamage("punch");
  const TraitEffects first{.firstHitDamagePercent = 50};
  CHECK(hitDamage("punch", partnerTraits(first), true) == withPercent(punch, 50));
  CHECK(hitDamage("punch", partnerTraits(first), false) == punch);
  BattleSetup setup = duel(evenStats(500, 200), evenStats(500, 200));
  Bench bench{setup};
  bench.fighter(1).combatant.level = 1;
  bench.fighter(PartnerId).combatant.traits = first;
  BattleContext context = bench.context();
  AttackInFlight attack =
      releasedAttack(PartnerId, 1, Bench::move("punch"), bench.fighter(PartnerId).position);
  attack.firstHit = true;
  handleOriginalAttack(context, attack);
  CHECK(bench.fighter(PartnerId).firstHitSpent);
}

TEST_CASE("traits: the damage taken changes after the damage floor") {
  const std::int32_t punch = hitDamage("punch");
  const Change sturdy = [](Bench& bench) {
    bench.fighter(1).combatant.traits = {.damageTakenPercent = -50};
  };
  CHECK(hitDamage("punch", sturdy) == withPercent(punch, -50));
}

TEST_CASE("traits: the versus rise counts only in versus battles") {
  const auto versusDamage = [](const TraitEffects& traits) {
    BattleSetup setup = duel(evenStats(500, 200), evenStats(500, 200));
    setup.kind = BattleKind::Versus;
    setup.scripted = true;
    setup.timeLimit = 99;
    setup.versus = VersusSetup{.rivalDiscipline = 40};
    Bench bench{setup};
    bench.fighter(1).combatant.level = 1;
    bench.fighter(PartnerId).combatant.traits = traits;
    BattleContext context = bench.context();
    handleOriginalAttack(context, releasedAttack(PartnerId, 1, Bench::move("punch"),
                                                 bench.fighter(PartnerId).position));
    return bench.fighter(1).pendingDamage;
  };
  const std::int32_t plain = versusDamage({});
  CHECK(versusDamage({.versusDamagePercent = 20}) == withPercent(plain, 20));
  CHECK(hitDamage("punch", partnerTraits({.versusDamagePercent = 20})) == hitDamage("punch"));
}

TEST_CASE("traits: critical_chance_percent replaces the critical chance where criticals exist") {
  BattleRules rules = originalRules();
  rules.extras.critical.on = true;
  rules.extras.critical.chancePercent = 0;
  rules.extras.critical.damagePercent = 200;
  Bench bench{duel(evenStats(500, 200), evenStats(500, 200)), 1, rules};
  BattleContext context = bench.context();
  const AttackInFlight attack =
      releasedAttack(PartnerId, 1, Bench::move("punch"), bench.fighter(PartnerId).position);
  CHECK(criticalDamage(context, attack, 30) == 30);
  bench.fighter(PartnerId).combatant.traits = {.criticalChancePercent = 100};
  CHECK(criticalDamage(context, attack, 30) == 60);
}

TEST_CASE("traits: immunities, the attacker's status chance and the duration") {
  Bench bench{duel(evenStats(1000, 100), evenStats(1000, 100))};
  BattleContext context = bench.context();
  bench.fighter(PartnerId).combatant.traits = {.statusImmunity = {.poison = true}};
  applyMoveStatus(context, PartnerId, Bench::move("poison_bite"), 1);
  CHECK_FALSE(bench.fighter(PartnerId).status.poisoned);

  bench.fighter(PartnerId).combatant.traits = {.statusChancePercent = -100};
  applyMoveStatus(context, 1, Bench::move("stun_slap"), PartnerId);
  CHECK_FALSE(bench.fighter(1).status.stunned);
  applyMoveStatus(context, 1, Bench::move("poison_bite"), PartnerId);
  CHECK(bench.fighter(1).status.poisoned);

  Bench plain{duel(evenStats(1000, 100), evenStats(1000, 100))};
  Bench longer{duel(evenStats(1000, 100), evenStats(1000, 100))};
  longer.fighter(1).combatant.traits = {.statusDurationPercent = 100};
  for (Bench* each : {&plain, &longer}) {
    BattleContext own = each->context();
    applyMoveStatus(own, 1, Bench::move("stun_slap"));
  }
  REQUIRE(plain.fighter(1).status.stunned);
  CHECK(longer.fighter(1).status.stunFrames == plain.fighter(1).status.stunFrames * 2);
}

TEST_CASE("traits: mp_cost_percent rounds, never goes below 1 and leaves finishers alone") {
  Bench bench{duel(evenStats(500, 200), evenStats(500, 200))};
  Fighter& partner = bench.fighter(PartnerId);
  partner.combatant.traits = {.mpCostPercent = -50};
  CHECK(traitMpCost(partner, testCatalog().at(Bench::move("punch")), 15) == 8);
  partner.combatant.traits = {.mpCostPercent = -99};
  CHECK(traitMpCost(partner, testCatalog().at(Bench::move("punch")), 5) == 1);
  CHECK(traitMpCost(partner, testCatalog().at(Bench::move("big_finish")), 5) == 5);
}

TEST_CASE("traits: enemy_accuracy_points change the enemies' hit chance against it") {
  Bench bench{duel(evenStats(500, 200), evenStats(500, 200))};
  BattleContext context = bench.context();
  const MoveRef punch = Bench::move("punch");
  bench.fighter(PartnerId).combatant.level = 4;
  const std::int32_t plain =
      bench.strategies.damage->hitChance(context.view(), 1, PartnerId, punch).percent;
  REQUIRE(plain > 10);
  bench.fighter(PartnerId).combatant.traits = {.enemyAccuracyPoints = -10};
  CHECK(bench.strategies.damage->hitChance(context.view(), 1, PartnerId, punch).percent ==
        plain - 10);
}

TEST_CASE("traits and perks: the learning roll bonus counts only on techniques it can learn") {
  BattleSetup setup = duel(evenStats(3000, 400), evenStats(200, 100), {"punch"}, {"dynamite_kick"});
  setup.partner.speciesMoves.at(0) = "dynamite_kick";
  setup.partner.traits = {.learnRollBonus = 50};
  setup.partner.learnRollBonus = 49;
  for (std::uint64_t seed = 1; seed <= 8; ++seed) {
    CAPTURE(seed);
    BattleSetup low = setup;
    low.learnChance = 1;
    Battle taught = startBattle(low, seed);
    runToEnd(taught);
    REQUIRE(resultOf(taught).outcome == Outcome::Victory);
    CHECK(resultOf(taught).learnedMoves.empty() == taught.state().seenMoves.empty());
    BattleSetup never = setup;
    never.learnChance = 0;
    Battle untaught = startBattle(never, seed);
    runToEnd(untaught);
    CHECK(resultOf(untaught).learnedMoves.empty());
  }
}

TEST_CASE("traits: injury_chance_percent changes the post-battle injury roll") {
  BattleSetup setup = duel(evenStats(3000, 400), evenStats(200, 300));
  setup.condition.tiredness = 100;
  setup.partner.traits = {.injuryChancePercent = -100};
  for (std::uint64_t seed = 1; seed <= 8; ++seed) {
    CAPTURE(seed);
    Battle battle = startBattle(setup, seed);
    runToEnd(battle);
    CHECK_FALSE(resultOf(battle).injured);
  }
}
