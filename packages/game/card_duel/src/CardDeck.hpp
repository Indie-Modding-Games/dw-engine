#pragma once

#include <CardDuelCards.hpp>
#include <CoreError.hpp>

#include <array>
#include <cstddef>
#include <cstdint>
#include <map>
#include <span>
#include <string_view>
#include <vector>

namespace dwe::ruleset {
struct Section;
}

// The player's own decks (rules/<id>/card_deck.yaml,
// apps/docs/modules/game/card_duel.md#building-a-deck).
namespace dwe::game::card_duel {

inline constexpr std::string_view CardDeckSectionName = "card_deck";

// Copies of each card.
using CardCounts = std::map<CardId, std::uint8_t>;

[[nodiscard]] std::int32_t copiesIn(const CardCounts& cards, CardId card);
[[nodiscard]] std::int32_t cardsIn(const CardCounts& cards);

// The cards of each kind a deck aims for when it fills by itself.
struct AutoDeckRules {
  std::array<std::int32_t, LevelCount> levels{};
  std::int32_t options = 0;
  std::int32_t evolves = 0;
  // The share of each of the deck's types, the most used first.
  std::vector<std::int32_t> types;
  // The copies of a card to take before looking for another one.
  std::int32_t copies = 1;
  std::vector<EvolveEffect> evolveEffects;
};

struct CardDeckRules {
  std::size_t decks = 0;
  std::size_t nameLength = 0;
  std::int32_t maxCopies = 0;
  std::int32_t minCreatures = 0;
  AutoDeckRules fill;
};

[[nodiscard]] core::Result<CardDeckRules> parseCardDeckRules(const ruleset::Section& section);

// Why a deck cannot duel, or a card cannot join it.
enum class DeckFault : std::uint8_t {
  None,
  // `count` copies the save does not own, or the card pack does not have.
  NotOwned,
  // More copies of `card` than a deck may have: `count` is the most.
  TooManyCopies,
  // `count` cards too many; for a card that would join, the deck is full.
  TooMany,
  // `count` cards missing.
  TooFew,
  // `count` creature cards missing.
  NoCreature,
};

struct DeckCheck {
  DeckFault fault = DeckFault::None;
  CardId card = 0;
  std::int32_t count = 0;

  [[nodiscard]] bool ok() const { return fault == DeckFault::None; }
  bool operator==(const DeckCheck&) const = default;
};

// Why two cards go well together, from the first one's side.
enum class PairReason : std::uint8_t { EvolvesFrom, EvolvesInto, Support, Supports };

struct CardPair {
  CardId card = 0;
  PairReason reason = PairReason::Support;
  bool operator==(const CardPair&) const = default;
};

inline constexpr std::size_t PairsShown = 3;

// What a deck may hold: the rules over a card pack and the cards a save owns. All three must
// outlive it.
class DeckRulebook {
public:
  DeckRulebook(const CardDuelData& data, const CardDeckRules& rules, const CardCounts& owned)
      : data_{&data}, rules_{&rules}, owned_{&owned} {}

  [[nodiscard]] const CardDuelData& data() const { return *data_; }
  [[nodiscard]] const CardDeckRules& rules() const { return *rules_; }
  [[nodiscard]] const CardCounts& owned() const { return *owned_; }

  // The first thing that keeps the deck from a duel.
  [[nodiscard]] DeckCheck check(const CardCounts& deck) const;
  // What keeps one more copy of a card out of the deck.
  [[nodiscard]] DeckCheck checkAdd(const CardCounts& deck, CardId card) const;
  // The copies a deck may have of a card: the ones owned, up to the limit.
  [[nodiscard]] std::int32_t usable(CardId card) const;
  // The copies in the deck the save does not own or the card pack does not have.
  [[nodiscard]] std::int32_t missing(const CardCounts& deck, CardId card) const;

  // The deck with its free places filled from the cards owned: it keeps every card it had, the
  // same deck and cards always give the same answer, and it stays short when nothing else fits.
  [[nodiscard]] CardCounts complete(CardCounts deck) const;
  // Up to PairsShown owned cards that go well with one, the ones already in the deck first.
  [[nodiscard]] std::vector<CardPair> pairs(const CardCounts& deck, CardId card) const;

private:
  const CardDuelData* data_;
  const CardDeckRules* rules_;
  const CardCounts* owned_;
};

// The deck's cards one by one; the ones past DeckSize are left out and a short deck ends in zeros.
[[nodiscard]] std::array<CardId, DeckSize> cardList(const CardCounts& deck);
[[nodiscard]] CardCounts countCards(std::span<const CardId> cards);

// The types of the creatures of a deck, the most used first.
[[nodiscard]] std::vector<std::uint8_t> deckTypes(const CardDuelData& data, const CardCounts& deck);

// A creature's HP and attacks added up.
[[nodiscard]] std::int32_t creatureStrength(const CreatureStats& creature);

} // namespace dwe::game::card_duel
