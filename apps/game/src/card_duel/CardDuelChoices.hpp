#pragma once

#include <CardDuel.hpp>

#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <vector>

#include "CardDuelPlan.hpp"

namespace dwe::app {

// Where the cursor can stop: a card of the hand, an attack, the deck (whose top card can be played
// as support) or the button that ends the stage.
enum class CardDuelSpotKind : std::uint8_t { Hand, Attack, Deck, Next };

struct CardDuelSpot {
  CardDuelSpotKind kind = CardDuelSpotKind::Next;
  std::int8_t slot = 0;

  bool operator==(const CardDuelSpot&) const = default;
};

// The player's choices in this stage of the turn, with the cursor on one: at first the first card
// that does something.
class CardDuelChoices {
public:
  CardDuelChoices() = default;
  CardDuelChoices(const game::card_duel::Duel& duel, std::uint8_t human);

  [[nodiscard]] const CardDuelPlan& plan() const { return plan_; }
  [[nodiscard]] std::span<const CardDuelSpot> spots() const { return spots_; }
  [[nodiscard]] std::size_t cursor() const { return cursor_; }
  [[nodiscard]] std::optional<CardDuelSpot> spot() const;
  // The plan of the card under the cursor, or none.
  [[nodiscard]] const CardDuelCardPlan* cardPlan() const;
  // Whether the cursor could stop there; if so it does.
  bool moveTo(CardDuelSpot spot);
  void step(int by);

private:
  CardDuelPlan plan_;
  std::vector<CardDuelSpot> spots_;
  std::size_t cursor_ = 0;
};

} // namespace dwe::app
