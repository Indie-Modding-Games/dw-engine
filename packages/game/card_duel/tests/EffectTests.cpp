#include <doctest/doctest.h>

#include "support/DuelFixture.hpp"

namespace {

using namespace dwe::game::card_duel;
using namespace dwe::game::card_duel::test;

constexpr std::int32_t Cap = 9990;

std::uint8_t cmp(EffectCompare compare) {
  return static_cast<std::uint8_t>(compare);
}

void act(Table& table, ActionKind kind, std::int32_t value, std::size_t slot = 0,
         bool quiet = false) {
  applySupportAction(table.run(quiet), 0, static_cast<std::uint8_t>(kind), value, slot);
}

TEST_CASE(
    "support values: add and multiply cap, subtract floors at 0, divide rounds down to tens") {
  CHECK(calcSupportValue(9000, op(EffectOp::Add), 1500, Cap) == Cap);
  CHECK(calcSupportValue(100, op(EffectOp::Subtract), 300, Cap) == 0);
  CHECK(calcSupportValue(400, op(EffectOp::Multiply), 30, Cap) == Cap);
  CHECK(calcSupportValue(0, op(EffectOp::Divide), 3, Cap) == 0);
  CHECK(calcSupportValue(300, op(EffectOp::Divide), 0, Cap) == 0);
  CHECK(calcSupportValue(500, op(EffectOp::Divide), 3, Cap) == 160);
  CHECK(calcSupportValue(20, op(EffectOp::Divide), 4, Cap) == 10);
}

TEST_CASE("support compares: the six operators") {
  CHECK(compareSupportValues(1, cmp(EffectCompare::Less), 2));
  CHECK(compareSupportValues(2, cmp(EffectCompare::LessEqual), 2));
  CHECK(compareSupportValues(3, cmp(EffectCompare::Greater), 2));
  CHECK(compareSupportValues(2, cmp(EffectCompare::GreaterEqual), 2));
  CHECK(compareSupportValues(1, cmp(EffectCompare::NotEqual), 2));
  CHECK(compareSupportValues(2, cmp(EffectCompare::Equal), 2));
  CHECK_FALSE(compareSupportValues(2, cmp(EffectCompare::Less), 2));
  CHECK(compareSupportValues(2, cmp(EffectCompare::Unset), 2));
  CHECK_FALSE(compareSupportValues(1, cmp(EffectCompare::Unset), 2));
  CHECK_FALSE(compareSupportValues(1, 6, 2));
}

TEST_CASE("support operands read the card's player as own and the other as foe") {
  Table table;
  table.active(0, 0, Second);
  table.active(1, 0, OtherRookie);
  table.fighter(0).hpBeforeBattle = 700;
  table.fighter(1).hpBeforeBattle = 300;
  table.fighter(0).attackDamage = {11, 22, 33};
  table.fighter(1).usedAttack = 2;
  table.hand(0, 1, Rookie);
  table.points(1, 2, Rookie);
  table.deck(1, {3, 4, 5});
  table.state.supportRegister = 42;
  const auto read = [&](EffectSource source, std::size_t slot = 0) {
    return supportOperand(table.state, 0, from(source), slot);
  };
  CHECK(read(EffectSource::OwnHp) == 700);
  CHECK(read(EffectSource::FoeHp) == 300);
  CHECK(read(EffectSource::OwnSpecialty) == 0);
  CHECK(read(EffectSource::FoeSpecialty) == 1);
  CHECK(read(EffectSource::OwnTriangle) == 22);
  CHECK(read(EffectSource::OwnAttackEach, 2) == 33);
  CHECK(read(EffectSource::OwnLevel) == 2);
  CHECK(read(EffectSource::FoeUsedAttack) == 2);
  CHECK(read(EffectSource::OwnHandCount) == 1);
  CHECK(read(EffectSource::FoePointCards) == 1);
  CHECK(read(EffectSource::FoeDeckCount) == 3);
  CHECK(read(EffectSource::OwnDiscardEmpty) == 1);
  CHECK(read(EffectSource::Register) == 42);
  CHECK(read(EffectSource::IsDefender) == 0);
  CHECK(supportOperand(table.state, 1, from(EffectSource::IsDefender), 0) == 1);
  CHECK(supportOperand(table.state, 0, k(-5), 0) == -5);
}

TEST_CASE("support operands: evolve depth and the foe's support kind") {
  Table table;
  table.active(0, 0, Rookie);
  table.active(1, 0, Rookie);
  CHECK(supportOperand(table.state, 0, from(EffectSource::OwnEvolveDepth), 0) == NoOperand);
  table.active(1, 1, Second);
  CHECK(supportOperand(table.state, 0, from(EffectSource::FoeEvolveDepth), 0) == NoOperand);
  table.active(1, 2, Third);
  CHECK(supportOperand(table.state, 0, from(EffectSource::FoeEvolveDepth), 0) == 1);
  CHECK(supportOperand(table.state, 0, from(EffectSource::FoeSupportKind), 0) == NoOperand);
  table.played(1, 5, OtherRookie);
  CHECK(supportOperand(table.state, 0, from(EffectSource::FoeSupportKind), 0) == 0);
}

TEST_CASE("a support effect runs its actions only when every condition holds") {
  Table table;
  table.active(0, 0, Rookie);
  table.active(1, 0, Rookie);
  table.fighter(0).hpBeforeBattle = 500;
  const EffectScript gated =
      script({action(ActionKind::SetRegister, k(7))},
             {condition(from(EffectSource::OwnHp), EffectCompare::Greater, k(600))});
  CHECK_FALSE(runSupportEffect(table.run(), 0, gated));
  CHECK(table.state.supportRegister == 0);
  table.fighter(0).hpBeforeBattle = 900;
  CHECK(runSupportEffect(table.run(), 0, gated));
  CHECK(table.state.supportRegister == 7);
}

TEST_CASE("an action's value is (c op1 b) op0 a") {
  Table table;
  table.active(0, 0, Rookie);
  table.active(1, 0, Rookie);
  table.fighter(0).hpBeforeBattle = 500;
  const EffectScript s = script({action(ActionKind::SetRegister, k(100), from(EffectSource::OwnHp),
                                        k(2), {op(EffectOp::Subtract), op(EffectOp::Multiply)})});
  runSupportEffect(table.run(), 0, s);
  CHECK(table.state.supportRegister == 900);
}

TEST_CASE("attack-each actions work out all three values before setting them") {
  Table table;
  table.active(0, 0, Rookie);
  table.active(1, 0, Rookie);
  table.fighter(1).attackDamage = {300, 200, 100};
  const EffectScript halve =
      script({action(ActionKind::SetFoeAttacks, k(2), from(EffectSource::FoeAttackEach), k(0),
                     {op(EffectOp::Divide), op(EffectOp::Add)})});
  runSupportEffect(table.run(), 0, halve);
  CHECK(table.fighter(1).attackDamage == std::array<std::int32_t, 3>{150, 100, 50});
  CHECK(table.fighter(1).shownAttacks == std::array<std::int32_t, 3>{150, 100, 50});
}

TEST_CASE("register actions set specialty, HP, attacks, forced attacks and the register") {
  Table table;
  table.active(0, 0, Rookie);
  table.active(1, 0, Rookie);
  act(table, ActionKind::SetFoeSpecialty, 7);
  CHECK(table.fighter(1).specialty == 2);
  act(table, ActionKind::SetOwnHp, 1230);
  CHECK(table.fighter(0).hp == 1230);
  CHECK(table.fighter(0).hpBeforeBattle == 1230);
  act(table, ActionKind::SetFoeTriangle, 50);
  CHECK(table.fighter(1).attackDamage[1] == 50);
  act(table, ActionKind::SetOwnCross, 70);
  CHECK(table.fighter(0).attackDamage[2] == 70);
  act(table, ActionKind::ForceFoeAttack, 6);
  CHECK(table.fighter(1).usedAttack == 2);
  CHECK(table.fighter(1).attackChoice == 2);
  act(table, ActionKind::SetRegister, 9);
  CHECK(table.state.supportRegister == 9);
}

TEST_CASE("flag actions: void, shift attack, revive, eat-up, counter, first attack") {
  Table table;
  table.active(0, 0, Rookie);
  table.active(1, 0, Rookie);
  act(table, ActionKind::VoidFoeCreatureSupport, 0);
  CHECK(table.fighter(1).flags.voided == 1);
  act(table, ActionKind::VoidFoeSupport, 0);
  CHECK(table.fighter(1).flags.voided == 3);
  table.fighter(1).usedAttack = 2;
  act(table, ActionKind::ShiftFoeAttack, 0);
  CHECK(table.fighter(1).usedAttack == 0);
  act(table, ActionKind::Revive, 300);
  CHECK(table.fighter(0).flags.revive);
  CHECK(table.fighter(0).reviveHp == 300);
  act(table, ActionKind::EatUp, 0);
  CHECK(table.fighter(0).flags.eatUp);
  table.fighter(1).flags.counter = true;
  act(table, ActionKind::Counter, 0);
  CHECK(table.fighter(0).flags.counter);
  CHECK_FALSE(table.fighter(1).flags.counter);
  act(table, ActionKind::FirstAttack, 0);
  CHECK(table.fighter(0).flags.firstAttack);
}

TEST_CASE("card actions: hand, deck, discard and point piles") {
  Table table;
  table.active(0, 0, Rookie);
  table.active(1, 0, Rookie);
  table.deck(1, {10, 11, 12, 13});
  act(table, ActionKind::MillFoeDeck, 2);
  CHECK(table.zones(1).deck.count() == 2);
  CHECK(table.zones(1).discard.count() == 2);
  act(table, ActionKind::RecoverFoeDiscard, 1);
  CHECK(table.zones(1).deck.count() == 3);
  table.points(0, 5, Rookie);
  table.points(0, 6, Rookie);
  act(table, ActionKind::DiscardOwnPoints, 1);
  CHECK(table.zones(0).points.count() == 1);
  table.hand(1, 20, Rookie);
  table.hand(1, 21, Rookie);
  act(table, ActionKind::DiscardFoeHand, 1);
  CHECK(table.zones(1).hand.count() == 1);
  table.deck(0, {14, 15});
  act(table, ActionKind::DrawOwn, 5);
  CHECK(table.zones(0).hand.count() == 2);
  CHECK(table.zones(0).deck.count() == 0);
  act(table, ActionKind::ShuffleFoeDeck, 0);
  CHECK(table.zones(1).deck.count() == 3);
}

TEST_CASE("discarding support cards keeps them in the discard pile (fix of the original's loss)") {
  Table table({option(FirstOption, script({}))});
  table.active(0, 0, Rookie);
  table.active(1, 0, Rookie);
  table.hand(1, 3, FirstOption);
  table.hand(1, 4, Rookie);
  act(table, ActionKind::DiscardFoeSupportCards, 0);
  CHECK(table.zones(1).hand.count() == 1);
  CHECK(table.zones(1).discard.contains(3));
  CHECK(cardsOf(table.state.player(1)) == 3);
}

TEST_CASE("returning the foe's hand puts the cards in the foe's own deck (fix of the original)") {
  Table table;
  table.active(0, 0, Rookie);
  table.active(1, 0, Rookie);
  table.hand(1, 3, Rookie);
  act(table, ActionKind::ReturnFoeHand, 1);
  CHECK(table.zones(1).deck.contains(3));
  CHECK(table.zones(0).deck.count() == 0);
}

TEST_CASE("draw partner takes the first partner card in the deck") {
  Table table;
  table.active(0, 0, Rookie);
  table.active(1, 0, Rookie);
  table.setCard(0, 7, Second);
  table.state.player(0).partners = {Second};
  table.deck(0, {5, 6, 7, 8});
  act(table, ActionKind::DrawPartner, 0);
  CHECK(table.zones(0).hand.contains(7));
  CHECK(table.zones(0).deck.count() == 3);
  CHECK(table.zones(0).deck.top() == 8);
}

TEST_CASE("a quiet run changes registers but moves no card") {
  Table table;
  table.active(0, 0, Rookie);
  table.active(1, 0, Rookie);
  table.deck(1, {10, 11});
  act(table, ActionKind::MillFoeDeck, 2, 0, true);
  CHECK(table.zones(1).deck.count() == 2);
  act(table, ActionKind::SetFoeHp, 10, 0, true);
  CHECK(table.fighter(1).hp == 10);
  CHECK(table.events.empty());
}

} // namespace
