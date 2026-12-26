#include <CardEffectWords.hpp>

#include <doctest/doctest.h>

#include "support/DuelFixture.hpp"

namespace {

using namespace dwe::game::card_duel;
using namespace dwe::game::card_duel::test;
using enum EffectSource;

constexpr std::array Plus{static_cast<std::uint8_t>(EffectOp::Add), std::uint8_t{0}};
constexpr std::array Times{static_cast<std::uint8_t>(EffectOp::Multiply), std::uint8_t{0}};

EffectAction ownAttacks(std::int16_t number, std::array<std::uint8_t, ActionOps> ops = Plus) {
  return action(ActionKind::SetOwnAttacks, k(number), from(OwnAttackEach), k(0), ops);
}

EffectSaying said(const EffectScript& effect) {
  auto saying = sayEffect(effect);
  REQUIRE(saying.has_value());
  return std::move(*saying);
}

EffectWord number(std::string_view name, std::int32_t value) {
  return {.name = name, .kind = EffectWordKind::Number, .value = value};
}

} // namespace

TEST_CASE("an effect says its condition and what it does") {
  const EffectSaying saying =
      said(script({ownAttacks(300)}, {condition(from(FoeSpecialty), EffectCompare::Equal, k(2))}));
  REQUIRE(saying.when.has_value());
  CHECK(saying.when->key == "if.colour.foe");
  CHECK(saying.when->words ==
        std::vector{EffectWord{.name = "colour", .kind = EffectWordKind::Colour, .value = 2}});
  CHECK_FALSE(saying.costs);
  REQUIRE(saying.effects.size() == 1);
  CHECK(saying.effects[0].key == "attack.own.plus");
  CHECK(saying.effects[0].words == std::vector{number("value", 300)});
}

TEST_CASE("a number with a phrase of its own takes it") {
  CHECK(said(script({ownAttacks(2, Times)})).effects[0].key == "attack.own.double");
  CHECK(said(script({ownAttacks(3, Times)})).effects[0].key == "attack.own.triple");
  // Nobody has written "five times".
  CHECK_FALSE(sayEffect(script({ownAttacks(5, Times)})).has_value());
}

TEST_CASE("the cards an effect needs to take are its price and come first") {
  const EffectSaying saying =
      said(script({ownAttacks(500), action(ActionKind::MillOwnDeck, k(7))},
                  {condition(from(OwnDeckCount), EffectCompare::GreaterEqual, k(7))}));
  REQUIRE(saying.when.has_value());
  CHECK(saying.costs);
  CHECK(saying.when->key == "deck.own.discard");
  CHECK(saying.when->words == std::vector{number("count", 7)});
  REQUIRE(saying.effects.size() == 1);
  CHECK(saying.effects[0].key == "attack.own.plus");
}

TEST_CASE("the rival's cards are no price, and are asked for when the effect does more with them") {
  const EffectSaying saying =
      said(script({action(ActionKind::MillOwnDeck, k(7)), action(ActionKind::MillFoeDeck, k(7))},
                  {condition(from(FoeDeckCount), EffectCompare::Greater, k(0))}));
  CHECK_FALSE(saying.costs);
  REQUIRE(saying.when.has_value());
  CHECK(saying.when->key == "if.deck.foe_at_least");
  CHECK(saying.when->words == std::vector{number("count", 1)});
  REQUIRE(saying.effects.size() == 1);
  CHECK(saying.effects[0].key == "deck.both.discard");

  const EffectSaying alone =
      said(script({action(ActionKind::DiscardFoePoints, k(1))},
                  {condition(from(FoePointCards), EffectCompare::GreaterEqual, k(1))}));
  CHECK_FALSE(alone.when.has_value());
}

TEST_CASE("cards asked of both hands are one condition") {
  const EffectSaying saying = said(
      script({action(ActionKind::DiscardOwnHand, k(4)), action(ActionKind::DiscardFoeHand, k(4))},
             {condition(from(OwnHandCount), EffectCompare::Greater, k(0)),
              condition(from(FoeHandCount), EffectCompare::Greater, k(0))}));
  REQUIRE(saying.when.has_value());
  CHECK(saying.when->key == "if.hand.both_any");
  CHECK_FALSE(saying.costs);
  REQUIRE(saying.effects.size() == 1);
  CHECK(saying.effects[0].key == "hand.both.discard_all");
}

TEST_CASE("the same change in two places is one phrase") {
  const EffectSaying signs = said(
      script({action(ActionKind::SetOwnCircle, k(0)), action(ActionKind::SetOwnTriangle, k(0))}));
  REQUIRE(signs.effects.size() == 1);
  CHECK(signs.effects[0].key == "sign.own.zero_two");
  CHECK(signs.effects[0].words ==
        std::vector<EffectWord>{{.name = "first", .kind = EffectWordKind::Attack, .value = 0},
                                {.name = "second", .kind = EffectWordKind::Attack, .value = 1}});

  const EffectSaying cards = said(
      script({action(ActionKind::MillFoeDeck, k(2)), action(ActionKind::DiscardFoeHand, k(1))}));
  REQUIRE(cards.effects.size() == 1);
  CHECK(cards.effects[0].key == "deck.foe.discard_and_hand");
  CHECK(cards.effects[0].words == std::vector{number("count", 2), number("hand", 1)});

  const EffectSaying whole = said(script(
      {action(ActionKind::DiscardFoeHand, k(4)), action(ActionKind::DiscardFoePoints, k(8))}));
  REQUIRE(whole.effects.size() == 1);
  CHECK(whole.effects[0].key == "hand.foe.discard_all_and_points");
}

TEST_CASE("what the player draws when the rival discards says who draws") {
  const EffectSaying deck =
      said(script({action(ActionKind::MillFoeDeck, k(2)), action(ActionKind::DrawOwn, k(1))},
                  {condition(from(FoeDeckCount), EffectCompare::GreaterEqual, k(2)),
                   condition(from(OwnDeckCount), EffectCompare::Greater, k(0))}));
  REQUIRE(deck.when.has_value());
  CHECK(deck.when->key == "if.deck.foe_at_least");
  REQUIRE(deck.effects.size() == 1);
  CHECK(deck.effects[0].key == "deck.foe.discard_and_draw");
  CHECK(deck.effects[0].words == std::vector{number("count", 2), number("draw", 1)});

  const EffectSaying points =
      said(script({action(ActionKind::DiscardFoePoints, k(1)), action(ActionKind::DrawOwn, k(1))},
                  {condition(from(FoePointCards), EffectCompare::GreaterEqual, k(1))}));
  REQUIRE(points.when.has_value());
  REQUIRE(points.effects.size() == 1);
  CHECK(points.effects[0].key == "points.foe.discard_and_draw");
}

TEST_CASE("an unset compare is said as the same value") {
  EffectCondition unset = condition(from(OwnUsedAttack), EffectCompare::Unset, k(1));
  const EffectSaying saying = said(script({action(ActionKind::FirstAttack, k(0))}, {unset}));
  REQUIRE(saying.when.has_value());
  CHECK(saying.when->key == "if.use.own");
  CHECK(saying.effects.at(0).key == "battle.first");
}

TEST_CASE("the same change to both players is one phrase") {
  const EffectSaying saying = said(
      script({action(ActionKind::ForceOwnAttack, k(1)), action(ActionKind::ForceFoeAttack, k(1))}));
  REQUIRE(saying.effects.size() == 1);
  CHECK(saying.effects[0].key == "use.both");
}

TEST_CASE("an evolve card names the levels its rule asks for") {
  const auto saying = sayEffect(EvolveEffect::ArmorUp);
  REQUIRE(saying.has_value());
  CHECK_FALSE(saying->when.has_value());
  REQUIRE(saying->effects.size() == 1);
  CHECK(saying->effects[0].key == "evolve.armor_up");
  CHECK(saying->effects[0].words ==
        std::vector<EffectWord>{{.name = "from", .kind = EffectWordKind::Level, .value = 1},
                                {.name = "low", .kind = EffectWordKind::Level, .value = 2},
                                {.name = "high", .kind = EffectWordKind::Level, .value = 3}});
}

TEST_CASE("the evolve card that changes nothing says so") {
  const auto saying = sayEffect(EvolveEffect::ArmorDown);
  REQUIRE(saying.has_value());
  REQUIRE(saying->effects.size() == 1);
  CHECK(saying->effects[0].key == "evolve.armor_down");
}

TEST_CASE("an effect that never happens says nothing") {
  CHECK_FALSE(sayEffect(EffectScript{}).has_value());
  CHECK_FALSE(sayEffect(script({ownAttacks(300)}, {}, 0)).has_value());
  EffectCondition never = condition(from(OwnUsedAttack), EffectCompare::Equal, k(1));
  never.compare = 9;
  CHECK_FALSE(sayEffect(script({ownAttacks(300)}, {never})).has_value());
}
