#include <CardDeck.hpp>
#include <CardDuelEffects.hpp>
#include <CoreYaml.hpp>
#include <Ruleset.hpp>

#include <doctest/doctest.h>

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <string>

#include "support/DuelFixture.hpp"

namespace {

using namespace dwe::game::card_duel;
using namespace dwe::game::card_duel::test;

constexpr CardId Middle = 4;
constexpr CardId Top = 7;
constexpr CardId Armored = 9;
constexpr CardId OtherType = 10;
constexpr CardId CircleOption = 100;
constexpr CardId TypeOption = 101;
constexpr CardId PlainOption = 105;
constexpr CardId NoSuchCard = 999;

std::string originalText() {
  const std::ifstream file{std::filesystem::path{DWE_ORIGINAL_RULES} / "card_deck.yaml"};
  std::ostringstream text;
  text << file.rdbuf();
  return text.str();
}

dwe::core::Result<CardDeckRules> parse(const std::string& yaml) {
  auto node = dwe::core::parseYaml(yaml);
  REQUIRE(node);
  return parseCardDeckRules({.name = std::string{CardDeckSectionName},
                             .owner = "original",
                             .file = "card_deck.yaml",
                             .node = std::move(*node)});
}

CardDeckRules originalRules() {
  auto rules = parse(originalText());
  REQUIRE(rules);
  return *rules;
}

EffectScript asksType(std::int16_t type) {
  return script({}, {condition(from(EffectSource::OwnSpecialty), EffectCompare::Equal, k(type))});
}

EffectScript raisesCircle() {
  return script({action(ActionKind::SetOwnCircle, k(200), from(EffectSource::OwnCircle))});
}

// Three types with four first, three second, two third and one armor card each (the type is the
// tens digit), options 100 to 105 and an evolve card of each effect from 200.
CardDuelData cards() {
  std::vector<CardDef> all;
  for (std::uint8_t type = 0; type < 3; ++type) {
    for (std::uint8_t card = 0; card < 10; ++card) {
      const Level level = card < 4   ? Level::First
                          : card < 7 ? Level::Second
                          : card < 9 ? Level::Third
                                     : Level::Armor;
      const auto hp = static_cast<std::int16_t>(500 + (card * 100) - (type * 10));
      all.push_back(
          creature(static_cast<CardId>((type * 10) + card), type, level, hp, {300, 200, 100}));
    }
  }
  all.push_back(option(CircleOption, raisesCircle()));
  for (std::int16_t type = 0; type < 4; ++type) {
    all.push_back(option(static_cast<CardId>(TypeOption + type), asksType(type)));
  }
  all.push_back(option(PlainOption, {}));
  for (std::uint8_t effect = 0; effect < EvolveEffectCount; ++effect) {
    all.push_back(evolveCard(static_cast<EvolveEffect>(effect)));
  }
  return {std::move(all), {}, {}};
}

struct Book {
  CardDuelData data = cards();
  CardDeckRules rules = originalRules();
  CardCounts owned = everyCard(3);
  DeckRulebook book{data, rules, owned};

  [[nodiscard]] CardCounts everyCard(std::uint8_t copies) const {
    CardCounts all;
    for (const CardDef& card : data.cards()) {
      all[card.id] = copies;
    }
    return all;
  }

  [[nodiscard]] std::int32_t count(const CardCounts& deck, auto&& fits) const {
    std::int32_t total = 0;
    for (const auto& [id, copies] : deck) {
      total += fits(*data.card(id)) ? copies : 0;
    }
    return total;
  }
};

} // namespace

TEST_CASE("the original deck rules: three decks, four copies and thirty places to fill") {
  const CardDeckRules rules = originalRules();
  CHECK(rules.decks == 3);
  CHECK(rules.nameLength == 24);
  CHECK(rules.maxCopies == 4);
  CHECK(rules.minCreatures == 1);
  const AutoDeckRules& fill = rules.fill;
  CHECK(fill.levels[0] + fill.levels[1] + fill.levels[2] + fill.levels[3] + fill.options +
            fill.evolves ==
        static_cast<std::int32_t>(DeckSize));
}

TEST_CASE("deck rules with a wrong value say which") {
  const auto broken = [](std::string_view from, std::string_view to) {
    std::string text = originalText();
    text.replace(text.find(from), from.size(), to);
    return !parse(text);
  };
  CHECK(broken("decks: 3", "decks: 0"));
  CHECK(broken("max_copies: 4", "max_copies: 0"));
  CHECK(broken("min_creatures: 1", "min_creatures: 31"));
  CHECK(broken("types: [2, 1]", "types: []"));
  CHECK(broken("evolve_effects: [0, 1, 2, 3, 5]", "evolve_effects: [8]"));
}

TEST_CASE("a deck of thirty owned cards with a creature can duel") {
  const Book rig;
  CardCounts deck;
  for (CardId card = 0; card < 10; ++card) {
    deck[card] = 3;
  }
  CHECK(rig.book.check(deck).ok());
  CHECK(countCards(cardList(deck)) == deck);
}

TEST_CASE("a deck that cannot duel says why") {
  Book rig;
  CHECK(rig.book.check({}) == DeckCheck{.fault = DeckFault::TooFew, .count = 30});

  CardCounts deck;
  for (CardId card = 0; card < 10; ++card) {
    deck[card] = 3;
  }
  deck[0] = 2;
  CHECK(rig.book.check(deck) == DeckCheck{.fault = DeckFault::TooFew, .count = 1});
  deck[0] = 3;
  deck[OtherType] = 2;
  CHECK(rig.book.check(deck) == DeckCheck{.fault = DeckFault::TooMany, .count = 2});
  deck.erase(OtherType);

  rig.owned[0] = 1;
  CHECK(rig.book.check(deck) == DeckCheck{.fault = DeckFault::NotOwned, .card = 0, .count = 2});
  rig.owned[0] = 9;
  deck[0] = 5;
  CHECK(rig.book.check(deck) ==
        DeckCheck{.fault = DeckFault::TooManyCopies, .card = 0, .count = 4});
}

TEST_CASE("a deck needs a creature to place on the field") {
  Book rig;
  rig.owned = rig.everyCard(4);
  CardCounts deck;
  for (CardId card = CircleOption; card <= PlainOption; ++card) {
    deck[card] = 4;
  }
  deck[FirstEvolveCard] = 4;
  deck[FirstEvolveCard + 1] = 2;
  CHECK(rig.book.check(deck) == DeckCheck{.fault = DeckFault::NoCreature, .count = 1});
  deck[FirstEvolveCard + 1] = 1;
  deck[0] = 1;
  CHECK(rig.book.check(deck).ok());
}

TEST_CASE("a deck may name a card the pack does not have: it is marked, not dropped") {
  Book rig;
  rig.owned[NoSuchCard] = 4;
  const CardCounts deck{{0, 3}, {NoSuchCard, 2}};
  CHECK(rig.book.missing(deck, NoSuchCard) == 2);
  CHECK(rig.book.missing(deck, 0) == 0);
  CHECK(rig.book.check(deck) ==
        DeckCheck{.fault = DeckFault::NotOwned, .card = NoSuchCard, .count = 2});
  CHECK(rig.book.usable(NoSuchCard) == 0);
}

TEST_CASE("one more copy is refused past the limit, past the ones owned and in a full deck") {
  Book rig;
  rig.owned[0] = 9;
  CHECK(rig.book.checkAdd({}, 0).ok());
  CHECK(rig.book.checkAdd({{0, 4}}, 0) ==
        DeckCheck{.fault = DeckFault::TooManyCopies, .card = 0, .count = 4});
  CHECK(rig.book.checkAdd({{1, 3}}, 1) ==
        DeckCheck{.fault = DeckFault::NotOwned, .card = 1, .count = 1});
  const CardCounts full = rig.book.complete({});
  REQUIRE(cardsIn(full) == static_cast<std::int32_t>(DeckSize));
  const auto free = std::ranges::find_if(
      rig.data.cards(), [&](const CardDef& card) { return copiesIn(full, card.id) == 0; });
  REQUIRE(free != rig.data.cards().end());
  CHECK(rig.book.checkAdd(full, free->id).fault == DeckFault::TooMany);
}

TEST_CASE("an empty deck fills with the shares of the rules and can duel") {
  const Book rig;
  const CardCounts deck = rig.book.complete({});
  CHECK(rig.book.check(deck).ok());
  const auto level = [&](Level wanted) {
    return rig.count(deck, [wanted](const CardDef& card) {
      return card.kind == CardKind::Creature && card.creature.level == wanted;
    });
  };
  CHECK(level(Level::First) == 11);
  CHECK(level(Level::Armor) == 0);
  CHECK(level(Level::Second) == 7);
  CHECK(level(Level::Third) == 4);
  CHECK(rig.count(deck, [](const CardDef& card) { return card.kind == CardKind::Option; }) == 6);
  CHECK(rig.count(deck, [](const CardDef& card) { return card.kind == CardKind::Evolve; }) == 2);
  CHECK(deckTypes(rig.data, deck) == std::vector<std::uint8_t>{0, 1});
  CHECK(rig.book.complete({}) == deck);
}

TEST_CASE("filling a deck keeps its cards and follows its types") {
  const Book rig;
  const CardCounts start{{20, 3}, {24, 2}, {PlainOption, 3}};
  const CardCounts deck = rig.book.complete(start);
  CHECK(cardsIn(deck) == static_cast<std::int32_t>(DeckSize));
  for (const auto& [card, copies] : start) {
    CHECK(copiesIn(deck, card) >= copies);
  }
  CHECK(deckTypes(rig.data, deck).front() == 2);
  // The option that asks for another type stays out while others are free.
  CHECK(copiesIn(deck, TypeOption) == 0);
}

TEST_CASE("filling a deck leaves the marked places alone and stops when nothing is left") {
  Book rig;
  rig.owned = {{0, 2}, {1, 1}, {FirstEvolveCard + 6, 1}};
  const CardCounts deck = rig.book.complete({{NoSuchCard, 2}, {5, 1}});
  CHECK(deck == CardCounts{{0, 2}, {1, 1}, {5, 1}, {FirstEvolveCard + 6, 1}, {NoSuchCard, 2}});
  CHECK(rig.book.complete(deck) == deck);
}

TEST_CASE("a creature goes well with what it evolves from and into, and with an option") {
  const Book rig;
  const auto pairs = rig.book.pairs({{1, 1}}, Middle);
  REQUIRE(pairs.size() == 3);
  // The one in the deck wins over stronger ones.
  CHECK(pairs[0] == CardPair{.card = 1, .reason = PairReason::EvolvesFrom});
  CHECK(pairs[1] == CardPair{.card = 8, .reason = PairReason::EvolvesInto});
  CHECK(pairs[2] == CardPair{.card = CircleOption, .reason = PairReason::Support});

  const auto top = rig.book.pairs({}, Top);
  // What it cannot evolve into leaves its place to another option.
  REQUIRE(top.size() == 3);
  CHECK(top[0].reason == PairReason::EvolvesFrom);
  CHECK(top[1].reason == PairReason::Support);
  CHECK(top[2].reason == PairReason::Support);

  const auto armored = rig.book.pairs({}, Armored);
  REQUIRE(armored.size() == 1);
  CHECK(armored[0] == CardPair{.card = FirstEvolveCard + 6, .reason = PairReason::Support});
}

TEST_CASE("an option goes well with the creatures it asks for, an evolve card with its level") {
  const Book rig;
  const auto typed = rig.book.pairs({}, TypeOption + 1);
  REQUIRE(typed.size() == PairsShown);
  CHECK(std::ranges::all_of(typed, [&](const CardPair& pair) {
    return rig.data.card(pair.card)->creature.specialty == 1 && pair.reason == PairReason::Supports;
  }));
  CHECK(rig.book.pairs({}, PlainOption).empty());
  CHECK(rig.book.pairs({}, NoSuchCard).empty());
  const auto skip = rig.book.pairs({}, FirstEvolveCard + 1);
  REQUIRE(skip.size() == PairsShown);
  CHECK(rig.data.card(skip[0].card)->creature.level == Level::Third);
}

TEST_CASE("only cards the save owns are suggested") {
  Book rig;
  rig.owned = {{Middle, 1}, {0, 0}, {2, 1}};
  const auto pairs = rig.book.pairs({}, Middle);
  REQUIRE(pairs.size() == 1);
  CHECK(pairs[0].card == 2);
}
