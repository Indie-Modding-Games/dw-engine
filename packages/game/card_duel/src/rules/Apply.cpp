#include "Turn.hpp"
#include "Zones.hpp"

namespace dwe::game::card_duel {

namespace {

void applyPreparation(DuelState& state, const Move& move, DuelEvents* events) {
  const PlayerIndex player = move.player;
  switch (move.kind) {
  case MoveKind::KeepHand:
    offerPlace(state, events);
    break;
  case MoveKind::Redraw:
    redrawHand(state, player, events, false);
    checkHand(state, events);
    break;
  case MoveKind::Place:
    state.player(player).fighter.statPenalty =
        static_cast<std::uint8_t>(state.player(player).card(move.index).creature.level);
    placeFromHand(state, player, move.index, events);
    offerCharge(state, events);
    break;
  case MoveKind::ChargePoints:
    chargePoints(state, player, move.index);
    emit(events, EventKind::PointsCharged, player, move.index, pointTotal(state, player));
    offerEvolveCard(state, events);
    break;
  default:
    break;
  }
}

void applyEvolvePhase(DuelState& state, const Move& move, DuelEvents* events) {
  const PlayerIndex player = move.player;
  switch (move.kind) {
  case MoveKind::PlayEvolveCard:
    playFromHand(state, player, move.index);
    emit(events, EventKind::EvolveCardPlayed, player, move.index);
    resolveEvolveCard(state, events);
    break;
  case MoveKind::CancelEvolveCard: {
    const CardRef card = state.player(player).zones.played;
    returnPlayedToHand(state, player);
    emit(events, EventKind::EvolveCardReturned, player, card);
    offerEvolveCard(state, events);
    break;
  }
  case MoveKind::Evolve:
    if (state.phase == Phase::EvolveTarget) {
      evolveWithCard(state, move.index, events);
    } else {
      evolvePlain(state, move.index, events);
    }
    break;
  default:
    break;
  }
}

void applySkip(DuelState& state, const Move& move, DuelEvents* events) {
  switch (state.phase) {
  case Phase::ChargePoints:
    offerEvolveCard(state, events);
    break;
  case Phase::PlayEvolveCard:
    offerEvolve(state, events);
    break;
  case Phase::EvolveTarget: {
    PlayerZones& zones = state.player(move.player).zones;
    const CardRef card = zones.played;
    zones.played = NoCard;
    zones.discard.putOnTop(card);
    emit(events, EventKind::EvolveCardDiscarded, move.player, card);
    beginBattle(state, events);
    break;
  }
  case Phase::Evolve:
    beginBattle(state, events);
    break;
  default:
    playSupport(state, move, events);
    break;
  }
}

} // namespace

void applyMove(DuelState& state, const Move& move, DuelEvents* events) {
  switch (move.kind) {
  case MoveKind::Attack:
    chooseAttack(state, move.player, static_cast<std::uint8_t>(move.index), events);
    break;
  case MoveKind::Support:
  case MoveKind::SupportFromDeck:
    playSupport(state, move, events);
    break;
  case MoveKind::Skip:
    applySkip(state, move, events);
    break;
  case MoveKind::PlayEvolveCard:
  case MoveKind::CancelEvolveCard:
  case MoveKind::Evolve:
    applyEvolvePhase(state, move, events);
    break;
  default:
    applyPreparation(state, move, events);
    break;
  }
}

} // namespace dwe::game::card_duel
