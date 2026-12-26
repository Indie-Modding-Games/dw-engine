#include <CardDuelLoader.hpp>

#include <doctest/doctest.h>

#include <string>
#include <string_view>

namespace {

using namespace dwe::game::card_duel;

constexpr std::string_view Cards = R"(cards:
  - id: 0
    kind: creature
    reward_rank: 1
    specialty: 2
    level: 0
    evolve_cost: 0
    point_value: 20
    hp: 600
    attacks: [300, 200, 100]
    cross_effect: 8
    support:
      priority: 2
      conditions:
        - operands: [[3, 0], [0, 0], [0, 0], [0, 500], [0, 0], [0, 0]]
          ops: [0, 0, 0, 0]
          compare: 2
      actions:
        - kind: 4
          operands: [[0, 100], [5, 0], [0, 0]]
          ops: [0, 0]
  - id: 1
    kind: option
    reward_rank: 0
    support:
      priority: 3
      conditions: []
      actions:
        - kind: 53
          operands: [[0, 0], [0, 0], [0, 0]]
          ops: [0, 0]
  - id: 2
    kind: evolve
    reward_rank: 2
    evolve_effect: 4
)";

std::string deckYaml(int card) {
  std::string cards;
  for (int i = 0; i < 30; ++i) {
    cards += (i == 0 ? "" : ", ") + std::to_string(card);
  }
  return "decks:\n  - id: 7\n    cards: [" + cards +
         "]\n    cpu_style: {place: 1, attack: 2, redraw: 3, support: 0}\n"
         "    stage: 4\n    stage_arg: 5\n    prize_pack: 6\n    partner_armor: 0\n";
}

constexpr std::string_view Ai = R"(voiding_cards: [1]
pile_effect_cards: [1]
revive_cards: []
recovery_cards: [0]
pile_effect_min_discard: [[1, 8]]
)";

} // namespace

TEST_CASE("the card list reads each kind with its fields and effect script") {
  auto cards = parseDuelCards(Cards);
  REQUIRE(cards);
  REQUIRE(cards->size() == 3);
  const CardDef& creature = (*cards)[0];
  CHECK(creature.kind == CardKind::Creature);
  CHECK(creature.creature.specialty == 2);
  CHECK(creature.creature.pointValue == 20);
  CHECK(creature.creature.attacks[2] == 100);
  CHECK(creature.creature.crossEffect == 8);
  CHECK(creature.support.priority == 2);
  REQUIRE(creature.support.conditions.size() == 1);
  CHECK(creature.support.conditions[0].operands[3].value == 500);
  CHECK(creature.support.conditions[0].compare == 2);
  REQUIRE(creature.support.actions.size() == 1);
  CHECK(creature.support.actions[0].operands[1].source == 5);
  CHECK((*cards)[1].kind == CardKind::Option);
  CHECK((*cards)[1].support.actions[0].kind == 53);
  CHECK((*cards)[2].evolve == EvolveEffect::Devolve);
}

TEST_CASE("the cards with an English text of the game's own are a list of ids") {
  const auto cards = parseOwnEnglishCards("own_english: [1, 0]\n");
  REQUIRE(cards);
  CHECK(*cards == std::vector<CardId>{1, 0});
  CHECK_FALSE(parseOwnEnglishCards("own_english: [first]\n"));
  CHECK_FALSE(parseOwnEnglishCards("cards: [1]\n"));
}

TEST_CASE("a card of an unknown kind or with a level out of range is an error") {
  CHECK_FALSE(parseDuelCards("cards:\n  - id: 0\n    kind: spell\n    reward_rank: 0\n"));
  std::string badLevel{Cards};
  badLevel.replace(badLevel.find("level: 0"), 8, "level: 4");
  CHECK_FALSE(parseDuelCards(badLevel));
}

TEST_CASE("a condition's compare byte reads whole, even one the original never matches") {
  std::string unknown{Cards};
  unknown.replace(unknown.find("compare: 2"), 10, "compare: 255");
  auto cards = parseDuelCards(unknown);
  REQUIRE(cards);
  CHECK((*cards)[0].support.conditions[0].compare == 255);
}

TEST_CASE("decks and computer lists must name known cards") {
  auto cards = parseDuelCards(Cards);
  auto decks = parseDuelDecks(deckYaml(0));
  auto ai = parseDuelAiLists(Ai);
  REQUIRE(cards);
  REQUIRE(decks);
  REQUIRE(ai);
  CHECK((*decks)[0].style.redraw == 3);
  CHECK((*decks)[0].prizePack == 6);
  CHECK(ai->pileEffectMinDiscard.size() == 1);
  auto data = makeCardDuelData(*cards, *decks, *ai);
  REQUIRE(data);
  CHECK(data->card(2) != nullptr);
  CHECK(data->card(9) == nullptr);
  CHECK(data->deck(7) != nullptr);
  auto badDecks = parseDuelDecks(deckYaml(9));
  REQUIRE(badDecks);
  CHECK_FALSE(makeCardDuelData(*cards, *badDecks, *ai));
}
