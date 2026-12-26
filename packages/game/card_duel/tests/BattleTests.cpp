#include <doctest/doctest.h>
#include <rules/Turn.hpp>

#include "support/DuelFixture.hpp"

namespace {

using namespace dwe::game::card_duel;
using namespace dwe::game::card_duel::test;

// Player 0 is the turn player; both use the attacks given.
void ready(Table& table, std::uint8_t attack0, std::uint8_t attack1) {
  table.fighter(0).usedAttack = attack0;
  table.fighter(0).attackChoice = attack0;
  table.fighter(1).usedAttack = attack1;
  table.fighter(1).attackChoice = attack1;
}

void creatures(Table& table, CardId mine, CardId theirs) {
  table.active(0, 0, mine);
  table.active(1, 0, theirs);
}

std::int32_t hpAfter(Table& table, std::uint8_t player) {
  return table.fighter(player).hpAfterBattle;
}

// Two first-level creatures on circle; player 0 plays the first option, player 1 the second.
void optionBattle(Table& table) {
  creatures(table, Rookie, Rookie);
  ready(table, 0, 0);
  table.played(0, 5, FirstOption);
  table.played(1, 5, FirstOption + 1);
  resolveBattle(table.run());
}

TEST_CASE("battle: the turn player strikes, the defender strikes back, hp is kept until applied") {
  Table table;
  creatures(table, Second, Rookie);
  ready(table, 1, 0);
  resolveBattle(table.run());
  CHECK(hpAfter(table, 1) == 100);
  CHECK(hpAfter(table, 0) == 700);
  CHECK(table.fighter(0).hp == 1000);
}

TEST_CASE("battle: a defender knocked out does not strike back") {
  Table table;
  creatures(table, Second, Rookie);
  ready(table, 0, 0);
  resolveBattle(table.run());
  CHECK(hpAfter(table, 1) == 0);
  CHECK(hpAfter(table, 0) == 1000);
}

TEST_CASE("battle: first attack lets the defender strike first; both cancel out") {
  Table table({option(FirstOption, script({action(ActionKind::FirstAttack, k(0))}))});
  creatures(table, Rookie, Second);
  ready(table, 0, 0);
  table.played(1, 5, FirstOption);
  resolveBattle(table.run());
  CHECK(hpAfter(table, 0) == 0);
  CHECK(hpAfter(table, 1) == 1000);

  table.played(0, 5, FirstOption);
  resolveBattle(table.run());
  CHECK(hpAfter(table, 1) == 700);
  CHECK(hpAfter(table, 0) == 0);
}

TEST_CASE("battle: an effect whose compare the disc left empty asks for that very attack") {
  const EffectCondition ownTriangle =
      condition(from(EffectSource::OwnUsedAttack), EffectCompare::Unset, k(1));
  Table table(
      {option(FirstOption, script({action(ActionKind::FirstAttack, k(0))}, {ownTriangle}))});
  creatures(table, Rookie, Pricey);
  table.played(1, 5, FirstOption);
  ready(table, 0, 1);
  resolveBattle(table.run());
  CHECK(hpAfter(table, 0) == 0);
  CHECK(hpAfter(table, 1) == 1200);

  ready(table, 0, 2);
  resolveBattle(table.run());
  CHECK(hpAfter(table, 1) == 900);
}

TEST_CASE("battle: a counter turns the foe's attack back and the foe deals nothing") {
  Table table({option(FirstOption, script({action(ActionKind::Counter, k(0))}))});
  creatures(table, Rookie, Second);
  ready(table, 0, 2);
  table.played(0, 5, FirstOption);
  resolveBattle(table.run());
  CHECK(table.fighter(0).flags.countered);
  CHECK(hpAfter(table, 1) == 800);
  CHECK(hpAfter(table, 0) == 500);
}

TEST_CASE("battle: the defender's counter turns the attack back") {
  Table table({option(FirstOption, script({action(ActionKind::Counter, k(0))}))});
  creatures(table, Second, Rookie);
  ready(table, 0, 1);
  table.played(1, 5, FirstOption);
  resolveBattle(table.run());
  CHECK(hpAfter(table, 1) == 500);
  CHECK(hpAfter(table, 0) == 400);
}

TEST_CASE("battle: crash deals the creature's HP and leaves it at 10") {
  Table table({creature(50, 0, Level::Second, 1000, {600, 400, 0}, 0, 10,
                        static_cast<std::uint8_t>(CrossEffect::Crash))});
  creatures(table, 50, Third);
  ready(table, 2, 0);
  resolveBattle(table.run());
  CHECK(hpAfter(table, 1) == 500);
  CHECK(hpAfter(table, 0) == 0);
}

TEST_CASE("battle: eat-up heals by the damage dealt, at most the foe's HP, capped") {
  Table table({creature(50, 0, Level::Second, 1000, {600, 400, 300}, 0, 10,
                        static_cast<std::uint8_t>(CrossEffect::EatUp))});
  creatures(table, 50, Rookie);
  ready(table, 2, 0);
  resolveBattle(table.run());
  CHECK(hpAfter(table, 1) == 200);
  CHECK(hpAfter(table, 0) == 1000);
  table.fighter(1).hp = 100;
  resolveBattle(table.run());
  CHECK(hpAfter(table, 0) == 1100);
}

TEST_CASE("battle: supports run by priority, 3 before 2 before 1, whatever the slot") {
  Table table({option(FirstOption, script({action(ActionKind::SetRegister, k(5))}, {}, 1)),
               option(FirstOption + 1, script({action(ActionKind::SetRegister, k(9))}, {}, 3))});
  optionBattle(table);
  CHECK(table.state.supportRegister == 5);
}

TEST_CASE("battle: a voided support does not run; an evolve card as support does nothing") {
  Table table({option(FirstOption, script({action(ActionKind::VoidFoeSupport, k(0))}, {}, 3)),
               option(FirstOption + 1, script({action(ActionKind::SetOwnCircle, k(0))}, {}, 1))});
  optionBattle(table);
  CHECK(hpAfter(table, 0) == 200);

  table.played(1, 6, FirstEvolveCard);
  resolveBattle(table.run());
  CHECK(hpAfter(table, 0) == 200);
}

TEST_CASE("battle: a cross effect only works with the cross attack") {
  Table table({creature(50, 0, Level::First, 500, {300, 200, 100}, 0, 10,
                        static_cast<std::uint8_t>(CrossEffect::ZeroCircle))});
  creatures(table, 50, Rookie);
  ready(table, 0, 0);
  resolveBattle(table.run());
  CHECK(hpAfter(table, 1) == 200);
  CHECK(hpAfter(table, 0) == 200);
  ready(table, 2, 0);
  resolveBattle(table.run());
  CHECK(hpAfter(table, 1) == 400);
  CHECK(hpAfter(table, 0) == 500);
}

TEST_CASE(
    "cross effects: counter only against the matching attack, triple only against the specialty") {
  Table table;
  creatures(table, Rookie, OtherRookie);
  ready(table, 2, 1);
  applyCrossEffect(table.run(), 0, static_cast<std::uint8_t>(CrossEffect::CounterCircle));
  CHECK_FALSE(table.fighter(0).flags.counter);
  applyCrossEffect(table.run(), 0, static_cast<std::uint8_t>(CrossEffect::CounterTriangle));
  CHECK(table.fighter(0).flags.counter);
  table.fighter(0).attackDamage[2] = 4000;
  applyCrossEffect(table.run(), 0, static_cast<std::uint8_t>(CrossEffect::TripleVsSpecialty0));
  CHECK(table.fighter(0).attackDamage[2] == 4000);
  applyCrossEffect(table.run(), 0, static_cast<std::uint8_t>(CrossEffect::TripleVsSpecialty1));
  CHECK(table.fighter(0).attackDamage[2] == 9990);
  CHECK(table.fighter(0).flags.tripled);
  applyCrossEffect(table.run(), 0, static_cast<std::uint8_t>(CrossEffect::VoidSupport));
  CHECK(table.fighter(1).flags.voided == 1);
  applyCrossEffect(table.run(), 0, static_cast<std::uint8_t>(CrossEffect::FirstAttack));
  CHECK(table.fighter(0).flags.firstAttack);
  applyCrossEffect(table.run(), 0, static_cast<std::uint8_t>(CrossEffect::ZeroCross));
  CHECK(table.fighter(1).attackDamage[2] == 0);
  CHECK(table.fighter(1).shownAttacks[2] == 0);
}

TEST_CASE("battle: every flag is cleared at the start of a battle") {
  Table table;
  creatures(table, Rookie, Rookie);
  ready(table, 0, 0);
  table.fighter(0).flags = {.counter = true,
                            .countered = true,
                            .firstAttack = true,
                            .voided = 3,
                            .crash = true,
                            .eatUp = true,
                            .tripled = true,
                            .revive = true};
  resolveBattle(table.run());
  CHECK_FALSE(table.fighter(0).flags.revive);
  CHECK(table.fighter(0).flags.voided == 0);
}

TEST_CASE("battle: the scene before the strikes shows the attacks the supports changed") {
  Table table{{option(FirstOption,
                      script({action(ActionKind::SetOwnAttacks, from(EffectSource::OwnAttackEach),
                                     k(2), k(0), {op(EffectOp::Multiply)})}))}};
  creatures(table, Rookie, Second);
  ready(table, 0, 0);
  table.hand(0, 5, FirstOption);
  table.state.phase = Phase::AttackerSupport;
  const Move move{.kind = MoveKind::Support, .player = 0, .index = 5};
  const DuelState scene = battleScene(table.state, move);
  DuelEvents events;
  applyMove(table.state, move, &events);
  std::vector<std::int32_t> strikes;
  for (const DuelEvent& event : events) {
    if (event.kind == EventKind::Strike) {
      strikes.push_back(event.value);
    }
  }
  REQUIRE_FALSE(strikes.empty());
  CHECK(scene.player(1).fighter.damageTaken == strikes.front());
  CHECK(scene.player(1).active() == 0);
  CHECK(scene.player(0).zones.played == 5);
  CHECK(scene.player(0).fighter.hp == 500);
  CHECK(scene.player(1).fighter.hpAfterBattle == 1000 - strikes.front());
}

TEST_CASE("a creature placed without evolving keeps a half or a quarter of its stats, in tens") {
  CHECK(placedStat(850, 0) == 850);
  CHECK(placedStat(850, 1) == 850);
  CHECK(placedStat(850, 2) == 420);
  CHECK(placedStat(850, 3) == 210);
}

} // namespace
