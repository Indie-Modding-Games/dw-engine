#include <doctest/doctest.h>
#include <rules/Evolve.hpp>

#include "support/DuelFixture.hpp"

namespace {

using namespace dwe::game::card_duel;
using namespace dwe::game::card_duel::test;

constexpr CardId OtherSecond = 50;

CardId evolveId(EvolveEffect effect) {
  return static_cast<CardId>(FirstEvolveCard + static_cast<CardId>(effect));
}

struct EvolveTable : Table {
  EvolveTable() : Table({creature(OtherSecond, 1, Level::Second, 900, {500, 300, 100})}) {
    active(0, 0, Rookie);
    active(1, 0, Rookie);
  }
  void withPoints(int cards) {
    for (int i = 0; i < cards; ++i) {
      points(0, nextPoint++, Rookie);
    }
  }
  void withEvolveCard(EvolveEffect effect) { played(0, 29, evolveId(effect)); }
  CardRef nextPoint = 20;

  bool into(CardId id) {
    setCard(0, 10, id);
    return canEvolveInto(state, 0, 10);
  }
};

TEST_CASE("plain evolve: same specialty, the next level, enough points") {
  EvolveTable table;
  CHECK_FALSE(table.into(Second));
  table.withPoints(2);
  CHECK(table.into(Second));
  CHECK_FALSE(table.into(Third));
  CHECK_FALSE(table.into(OtherSecond));
  CHECK_FALSE(table.into(Pricey));
}

TEST_CASE("plain evolve: from an armor level never; armor counts as the first level") {
  EvolveTable table;
  table.withPoints(3);
  table.active(0, 1, ArmorCard);
  CHECK_FALSE(table.into(Second));
}

TEST_CASE("plain evolve needs no non-evolve card in play") {
  EvolveTable table;
  table.withPoints(2);
  table.played(0, 29, OtherRookie);
  CHECK_FALSE(table.into(Second));
}

TEST_CASE("evolve card 0: 20 points more, any specialty") {
  EvolveTable table;
  table.withEvolveCard(EvolveEffect::PlusPoints);
  CHECK(table.into(Second));
  CHECK(table.into(OtherSecond));
  table.withPoints(5);
  CHECK_FALSE(table.into(Pricey));
  table.withPoints(1);
  CHECK(table.into(Pricey));
}

TEST_CASE("evolve card 1: from the first level straight to the third") {
  EvolveTable table;
  table.withEvolveCard(EvolveEffect::SkipLevel);
  CHECK_FALSE(table.into(Third));
  table.withPoints(3);
  CHECK(table.into(Third));
  CHECK_FALSE(table.into(Second));
}

TEST_CASE("evolve card 2: free, unless the creature was placed weakened") {
  EvolveTable table;
  table.withEvolveCard(EvolveEffect::Free);
  CHECK(table.into(Second));
  CHECK_FALSE(table.into(OtherSecond));
  table.fighter(0).statPenalty = 2;
  CHECK_FALSE(table.into(Second));
}

TEST_CASE("evolve card 3: a card of the same level, any specialty") {
  EvolveTable table;
  table.withEvolveCard(EvolveEffect::SameLevel);
  CHECK(table.into(OtherRookie));
  CHECK_FALSE(table.into(Second));
}

TEST_CASE("evolve card 4: devolve needs a creature below") {
  EvolveTable table;
  table.withEvolveCard(EvolveEffect::Devolve);
  CHECK_FALSE(canEvolveAtAll(table.state, 0));
  table.active(0, 1, Second);
  CHECK(canEvolveAtAll(table.state, 0));
}

TEST_CASE("evolve card 5: always") {
  EvolveTable table;
  table.withEvolveCard(EvolveEffect::Always);
  CHECK(table.into(Pricey));
  CHECK(table.into(OtherRookie));
}

TEST_CASE("evolve cards 6 and 7: up from and down from the armor level") {
  EvolveTable table;
  table.withEvolveCard(EvolveEffect::ArmorUp);
  table.withPoints(2);
  CHECK_FALSE(table.into(Second));
  table.active(0, 1, ArmorCard);
  CHECK(table.into(Second));
  CHECK_FALSE(table.into(Third));
  CHECK_FALSE(table.into(OtherSecond));
  table.withEvolveCard(EvolveEffect::ArmorDown);
  CHECK(canEvolveAtAll(table.state, 0));
}

TEST_CASE("any evolve: a hand card that passes") {
  EvolveTable table;
  CHECK_FALSE(canEvolveAtAll(table.state, 0));
  table.withPoints(2);
  table.hand(0, 11, Second);
  CHECK(canEvolveAtAll(table.state, 0));
}

} // namespace
