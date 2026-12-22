#include "CardDuelChoices.hpp"

#include <algorithm>

#include "CardDuelCommand.hpp"

namespace dwe::app {
namespace {

namespace duel = game::card_duel;

std::vector<CardDuelSpot> attackSpots() {
  std::vector<CardDuelSpot> spots;
  for (std::size_t slot = 0; slot < duel::AttackCount; ++slot) {
    spots.push_back({.kind = CardDuelSpotKind::Attack, .slot = static_cast<std::int8_t>(slot)});
  }
  return spots;
}

std::vector<CardDuelSpot> stageSpots(std::span<const duel::CardRef> hand, bool fromDeck) {
  std::vector<CardDuelSpot> spots;
  for (std::size_t slot = 0; slot < hand.size(); ++slot) {
    if (hand[slot] != duel::NoCard) {
      spots.push_back({.kind = CardDuelSpotKind::Hand, .slot = static_cast<std::int8_t>(slot)});
    }
  }
  if (fromDeck) {
    spots.push_back({.kind = CardDuelSpotKind::Deck});
  }
  spots.push_back({.kind = CardDuelSpotKind::Next});
  return spots;
}

} // namespace

CardDuelChoices::CardDuelChoices(const duel::Duel& duel, std::uint8_t human)
    : plan_{planCardDuel(duel, human)} {
  const duel::Phase phase = duel.state().phase;
  if (phase == duel::Phase::Attack) {
    spots_ = attackSpots();
  } else if (phase != duel::Phase::Over) {
    spots_ = stageSpots(duel.state().player(human).zones.hand.slots(), plan_.fromDeck);
  }
  for (std::size_t slot = 0; slot < plan_.hand.size(); ++slot) {
    if (plan_.hand.at(slot).useful) {
      moveTo({.kind = CardDuelSpotKind::Hand, .slot = static_cast<std::int8_t>(slot)});
      break;
    }
  }
}

std::optional<CardDuelSpot> CardDuelChoices::spot() const {
  return cursor_ < spots_.size() ? std::optional{spots_[cursor_]} : std::nullopt;
}

const CardDuelCardPlan* CardDuelChoices::cardPlan() const {
  const auto at = spot();
  return at && at->kind == CardDuelSpotKind::Hand
             ? &plan_.hand.at(static_cast<std::size_t>(at->slot))
             : nullptr;
}

bool CardDuelChoices::moveTo(CardDuelSpot spot) {
  const auto found = std::ranges::find(spots_, spot);
  if (found == spots_.end()) {
    return false;
  }
  cursor_ = static_cast<std::size_t>(found - spots_.begin());
  return true;
}

void CardDuelChoices::step(int by) {
  cursor_ = stepCursor(cursor_, by, spots_.size());
}

} // namespace dwe::app
