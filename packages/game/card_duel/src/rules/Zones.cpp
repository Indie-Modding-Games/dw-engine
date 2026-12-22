#include "Zones.hpp"

#include <algorithm>
#include <utility>

namespace dwe::game::card_duel {

CardRow::CardRow(std::size_t size) : size_(std::min(size, DeckSize)) {
  slots_.fill(NoCard);
}

std::size_t CardRow::count() const {
  return static_cast<std::size_t>(
      std::ranges::count_if(slots(), [](CardRef c) { return c != NoCard; }));
}

bool CardRow::contains(CardRef card) const {
  return std::ranges::find(slots(), card) != slots().end();
}

CardRef CardRow::top() const {
  const auto found = std::ranges::find_if(slots(), [](CardRef c) { return c != NoCard; });
  return found == slots().end() ? NoCard : *found;
}

CardRef CardRow::takeTop() {
  for (std::size_t i = 0; i < size_; ++i) {
    if (slots_[i] != NoCard) {
      return std::exchange(slots_[i], NoCard);
    }
  }
  return NoCard;
}

bool CardRow::putOnTop(CardRef card) {
  for (std::size_t i = size_; i-- > 0;) {
    if (slots_[i] == card) {
      return false;
    }
    if (slots_[i] == NoCard) {
      slots_[i] = card;
      return true;
    }
  }
  return false;
}

int CardRow::addToFirstFree(CardRef card) {
  for (std::size_t i = 0; i < size_; ++i) {
    if (slots_[i] == NoCard) {
      slots_[i] = card;
      return static_cast<int>(i);
    }
  }
  return -1;
}

int CardRow::remove(CardRef card) {
  for (std::size_t i = 0; i < size_; ++i) {
    if (card != NoCard && slots_[i] == card) {
      slots_[i] = NoCard;
      return static_cast<int>(i);
    }
  }
  return -1;
}

void CardRow::shuffle(std::int32_t passes, ruleset::Random& random) {
  const auto filled = static_cast<std::int32_t>(count());
  if (filled < 2) {
    return;
  }
  const auto first = size_ - static_cast<std::size_t>(filled);
  for (std::int32_t pass = 0; pass < passes; ++pass) {
    for (std::size_t i = first; i < size_; ++i) {
      std::swap(slots_[i], slots_[static_cast<std::size_t>(random.below(filled)) + first]);
    }
  }
}

bool PlayerState::handHas(CardKind kind) const {
  return std::ranges::any_of(zones.hand.slots(),
                             [&](CardRef c) { return c != NoCard && card(c).kind == kind; });
}

bool PlayerState::isPartner(CardRef ref) const {
  return std::ranges::find(partners, deck[static_cast<std::size_t>(ref)]) != partners.end();
}

CardRef drawToHand(DuelState& state, PlayerIndex player, DuelEvents* events) {
  PlayerZones& zones = state.player(player).zones;
  if (zones.deck.count() == 0 || zones.hand.emptyCount() == 0) {
    return NoCard;
  }
  const CardRef card = zones.deck.takeTop();
  zones.hand.addToFirstFree(card);
  emit(events, EventKind::Drew, player, card);
  return card;
}

void drawUntilFull(DuelState& state, PlayerIndex player, DuelEvents* events) {
  while (drawToHand(state, player, events) != NoCard) {
  }
}

void redrawHand(DuelState& state, PlayerIndex player, DuelEvents* events, bool forced) {
  PlayerZones& zones = state.player(player).zones;
  emit(events, EventKind::Redrew, player, NoCard, forced ? 1 : 0);
  for (std::size_t slot = 0; slot < HandSize; ++slot) {
    const CardRef card = zones.hand.at(slot);
    if (card != NoCard) {
      zones.discard.putOnTop(card);
      zones.hand.remove(card);
      emit(events, EventKind::CardDiscarded, player, card);
    }
  }
  drawUntilFull(state, player, events);
}

void discardCard(DuelState& state, PlayerIndex player, CardRef card, DuelEvents* events) {
  PlayerZones& zones = state.player(player).zones;
  if (zones.hand.remove(card) == -1) {
    zones.stack.remove(card);
  }
  zones.discard.putOnTop(card);
  emit(events, EventKind::CardDiscarded, player, card);
}

void discardStack(DuelState& state, PlayerIndex player, DuelEvents* events) {
  while (state.player(player).active() != NoCard) {
    discardCard(state, player, state.player(player).active(), events);
  }
}

void discardPoints(DuelState& state, PlayerIndex player, DuelEvents* events) {
  PlayerZones& zones = state.player(player).zones;
  for (CardRef card = zones.points.top(); card != NoCard; card = zones.points.top()) {
    zones.discard.putOnTop(card);
    zones.points.remove(card);
    emit(events, EventKind::PointsDiscarded, player, card);
  }
}

void discardPlayed(DuelState& state, PlayerIndex player, DuelEvents* events) {
  PlayerZones& zones = state.player(player).zones;
  const CardRef card = std::exchange(zones.played, NoCard);
  if (card != NoCard) {
    zones.discard.putOnTop(card);
    emit(events, EventKind::CardDiscarded, player, card);
  }
}

std::int32_t placedStat(std::int32_t value, std::uint8_t statPenalty) {
  const int shift = std::max(static_cast<int>(statPenalty) - 1, 0);
  return (value >> shift) / 10 * 10;
}

bool placeActive(DuelState& state, PlayerIndex player, CardRef card) {
  PlayerState& self = state.player(player);
  if (card == NoCard || (!self.zones.stack.contains(card) && !self.zones.stack.putOnTop(card))) {
    return false;
  }
  const CreatureStats& stats = self.card(card).creature;
  const auto scaled = [&self](std::int32_t value) {
    return placedStat(value, self.fighter.statPenalty);
  };
  Fighter& fighter = self.fighter;
  fighter.specialty = stats.specialty;
  fighter.hp = scaled(stats.hp);
  for (std::size_t i = 0; i < AttackCount; ++i) {
    fighter.baseAttacks[i] = scaled(stats.attacks[i]);
  }
  fighter.shownAttacks = fighter.baseAttacks;
  fighter.hasBattled = false;
  return true;
}

bool placeFromHand(DuelState& state, PlayerIndex player, CardRef card, DuelEvents* events) {
  PlayerZones& zones = state.player(player).zones;
  if (zones.stack.emptyCount() == 0 || zones.hand.remove(card) == -1) {
    return false;
  }
  placeActive(state, player, card);
  emit(events, EventKind::Placed, player, card, state.player(player).fighter.statPenalty);
  return true;
}

bool playFromHand(DuelState& state, PlayerIndex player, CardRef card) {
  PlayerZones& zones = state.player(player).zones;
  if (zones.played != NoCard) {
    return false;
  }
  const int slot = zones.hand.remove(card);
  if (slot == -1) {
    return false;
  }
  zones.played = card;
  zones.playedFromSlot = static_cast<std::int8_t>(slot);
  return true;
}

bool playDeckTop(DuelState& state, PlayerIndex player) {
  PlayerZones& zones = state.player(player).zones;
  if (zones.deck.count() == 0 || zones.played != NoCard) {
    return false;
  }
  zones.played = zones.deck.takeTop();
  zones.playedFromSlot = -1;
  return true;
}

void returnPlayedToHand(DuelState& state, PlayerIndex player) {
  PlayerZones& zones = state.player(player).zones;
  const CardRef card = std::exchange(zones.played, NoCard);
  if (card == NoCard) {
    return;
  }
  if (zones.playedFromSlot >= 0) {
    zones.hand.set(static_cast<std::size_t>(zones.playedFromSlot), card);
  } else {
    zones.deck.putOnTop(card);
  }
}

bool chargePoints(DuelState& state, PlayerIndex player, CardRef card) {
  PlayerZones& zones = state.player(player).zones;
  if (zones.points.emptyCount() == 0 || zones.hand.remove(card) == -1) {
    return false;
  }
  zones.points.putOnTop(card);
  return true;
}

std::int32_t pointTotal(const DuelState& state, PlayerIndex player) {
  const PlayerState& self = state.player(player);
  std::int32_t total = 0;
  for (const CardRef card : self.zones.points.slots()) {
    if (card != NoCard) {
      total += self.card(card).creature.pointValue;
    }
  }
  return std::min(total, state.rules.pointCap);
}

CardRef takePartnerCard(DuelState& state, PlayerIndex player) {
  PlayerState& self = state.player(player);
  CardRow& deck = self.zones.deck;
  for (std::size_t i = 0; i < deck.size(); ++i) {
    const CardRef card = deck.at(i);
    if (card == NoCard || !self.isPartner(card)) {
      continue;
    }
    for (std::size_t j = i; j > 0; --j) {
      deck.set(j, deck.at(j - 1));
    }
    deck.set(0, NoCard);
    return card;
  }
  return NoCard;
}

} // namespace dwe::game::card_duel
