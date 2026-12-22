#include "Turn.hpp"

#include "Evolve.hpp"
#include "Zones.hpp"

namespace dwe::game::card_duel {

namespace {

void discardEvolveCard(DuelState& state, DuelEvents* events) {
  PlayerZones& zones = state.player(me(state)).zones;
  const CardRef card = zones.played;
  if (card == NoCard) {
    return;
  }
  zones.played = NoCard;
  zones.discard.putOnTop(card);
  emit(events, EventKind::EvolveCardDiscarded, me(state), card);
}

void placeEvolved(DuelState& state, CardRef card, std::int32_t effect, DuelEvents* events) {
  PlayerState& self = state.player(me(state));
  self.zones.hand.remove(card);
  placeActive(state, me(state), card);
  emit(events, EventKind::Evolved, me(state), card, effect);
}

// The devolve card: the active creature goes and the one below comes back at full strength with
// double HP.
void devolve(DuelState& state, DuelEvents* events) {
  PlayerState& self = state.player(me(state));
  discardCard(state, me(state), self.active(), events);
  self.fighter.statPenalty = 0;
  placeActive(state, me(state), self.active());
  self.fighter.hp *= 2;
  emit(events, EventKind::Devolved, me(state), self.active(), self.fighter.hp);
}

} // namespace

void beginTurn(DuelState& state, DuelEvents* events) {
  ++state.turn;
  for (PlayerState& player : state.players) {
    player.fighter.attackChoice = NoAttack;
  }
  emit(events, EventKind::TurnStarted, me(state), NoCard, static_cast<std::int32_t>(state.turn));
  drawUntilFull(state, me(state), events);
  checkHand(state, events);
}

void checkHand(DuelState& state, DuelEvents* events) {
  PlayerState& self = state.player(me(state));
  while (self.active() == NoCard && !self.handHas(CardKind::Creature)) {
    if (self.zones.deck.count() == 0) {
      endDuel(state, me(state) ^ 1U, DuelEndReason::NoCreatures, events);
      return;
    }
    redrawHand(state, me(state), events, true);
  }
  if (self.zones.deck.count() == 0) {
    offerPlace(state, events);
    return;
  }
  state.phase = Phase::Redraw;
}

void offerPlace(DuelState& state, DuelEvents* events) {
  if (state.player(me(state)).active() == NoCard) {
    state.phase = Phase::Place;
    return;
  }
  offerCharge(state, events);
}

void offerCharge(DuelState& state, DuelEvents* events) {
  const PlayerState& self = state.player(me(state));
  if (self.handHas(CardKind::Creature) && self.zones.points.emptyCount() != 0) {
    state.phase = Phase::ChargePoints;
    return;
  }
  offerEvolveCard(state, events);
}

void offerEvolveCard(DuelState& state, DuelEvents* events) {
  if (state.player(me(state)).handHas(CardKind::Evolve)) {
    state.phase = Phase::PlayEvolveCard;
    return;
  }
  offerEvolve(state, events);
}

void resolveEvolveCard(DuelState& state, DuelEvents* events) {
  const CardDef* card = playedEvolveCard(state, me(state));
  if (card == nullptr || !canEvolveAtAll(state, me(state))) {
    discardEvolveCard(state, events);
    offerEvolve(state, events);
    return;
  }
  switch (card->evolve) {
  case EvolveEffect::Devolve:
    devolve(state, events);
    break;
  case EvolveEffect::ArmorDown:
    break;
  default:
    state.phase = Phase::EvolveTarget;
    return;
  }
  discardEvolveCard(state, events);
  beginBattle(state, events);
}

void evolveWithCard(DuelState& state, CardRef card, DuelEvents* events) {
  PlayerState& self = state.player(me(state));
  const EvolveEffect effect = playedEvolveCard(state, me(state))->evolve;
  switch (effect) {
  case EvolveEffect::SameLevel:
  case EvolveEffect::ArmorUp:
    discardCard(state, me(state), self.active(), events);
    break;
  case EvolveEffect::Always:
    discardStack(state, me(state), events);
    break;
  default:
    break;
  }
  self.fighter.statPenalty = 0;
  placeEvolved(state, card, static_cast<std::int32_t>(effect), events);
  if (effect != EvolveEffect::Free && effect != EvolveEffect::Always) {
    discardPoints(state, me(state), events);
  }
  discardEvolveCard(state, events);
  beginBattle(state, events);
}

void offerEvolve(DuelState& state, DuelEvents* events) {
  if (canEvolveAtAll(state, me(state))) {
    state.phase = Phase::Evolve;
    return;
  }
  beginBattle(state, events);
}

void evolvePlain(DuelState& state, CardRef card, DuelEvents* events) {
  placeEvolved(state, card, -1, events);
  discardPoints(state, me(state), events);
  offerEvolve(state, events);
}

void endDuel(DuelState& state, std::uint8_t winner, DuelEndReason reason, DuelEvents* events) {
  state.winner = static_cast<std::int8_t>(winner);
  state.phase = Phase::Over;
  emit(events, EventKind::DuelOver, winner, NoCard, static_cast<std::int32_t>(reason));
}

} // namespace dwe::game::card_duel
