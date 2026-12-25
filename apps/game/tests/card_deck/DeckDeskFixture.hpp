#pragma once

#include <CardDecks.hpp>

#include <cstdint>
#include <initializer_list>
#include <string_view>
#include <utility>
#include <vector>

#include "card_deck/CardDeckMenu.hpp"
#include "packages/game/card_duel/tests/support/DuelFixture.hpp"

namespace dwe::app::test {

// Fourteen creatures of two types, cards 0 to 13 from the strongest, two options (100, 101) and an
// evolve card: the player has three copies of each.
inline game::card_duel::CardDuelData deskCards() {
  std::vector<game::card_duel::CardDef> cards;
  for (std::uint8_t card = 0; card < 14; ++card) {
    const auto level = card < 4 ? game::card_duel::Level::Second : game::card_duel::Level::First;
    const auto hp = static_cast<std::int16_t>(2000 - (card * 100));
    cards.push_back(game::card_duel::test::creature(card, card % 2, level, hp, {300, 200, 100}));
  }
  cards.push_back(game::card_duel::test::option(100, {}));
  cards.push_back(game::card_duel::test::option(101, {}));
  cards.push_back(game::card_duel::test::evolveCard(game::card_duel::EvolveEffect::PlusPoints));
  return {std::move(cards), {}, {}};
}

inline game::card_duel::CardDeckRules deskRules() {
  game::card_duel::CardDeckRules rules;
  rules.decks = 3;
  rules.nameLength = 8;
  rules.maxCopies = 4;
  rules.minCreatures = 1;
  rules.fill = {.levels = {18, 0, 6, 0},
                .options = 4,
                .evolves = 2,
                .types = {1, 1},
                .copies = 2,
                .evolveEffects = {game::card_duel::EvolveEffect::PlusPoints}};
  return rules;
}

// A desk of made-up cards that counts how many times the decks were kept.
class Desk final : public session::DeckDesk {
public:
  explicit Desk(game::card_duel::CardCounts deck = {})
      : shelf_{{{.name = {}, .cards = std::move(deck)}}, 0} {
    for (const game::card_duel::CardDef& card : data_.cards()) {
      owned_[card.id] = 3;
    }
  }

  std::optional<game::card_duel::DeckRulebook> rulebook() override {
    return game::card_duel::DeckRulebook{data_, rules_, owned_};
  }
  game::card_duel::DeckShelf& shelf() override { return shelf_; }
  void keep() override { ++kept; }

  int kept = 0;

private:
  game::card_duel::CardDuelData data_ = deskCards();
  game::card_duel::CardDeckRules rules_ = deskRules();
  game::card_duel::CardCounts owned_;
  game::card_duel::DeckShelf shelf_;
};

// Ten creatures with three copies each: a deck that can duel.
inline game::card_duel::CardCounts finishedDeck() {
  game::card_duel::CardCounts deck;
  for (game::card_duel::CardId card = 0; card < 10; ++card) {
    deck[card] = 3;
  }
  return deck;
}

struct OpenDesk {
  Desk desk;
  CardDeckMenu menu;

  explicit OpenDesk(game::card_duel::CardCounts deck = {}) : desk{std::move(deck)} {
    REQUIRE(menu.open(desk));
  }
  void act(std::initializer_list<std::string_view> actions) {
    for (const std::string_view action : actions) {
      menu.act(action);
    }
  }
  [[nodiscard]] std::int32_t copies(game::card_duel::CardId card) const {
    return game::card_duel::copiesIn(menu.deck(), card);
  }
};

} // namespace dwe::app::test
