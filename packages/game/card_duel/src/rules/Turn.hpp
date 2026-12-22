#pragma once

#include <CardDuel.hpp>

// The steps of the duel loop (duel.c: the turn steps 1 to 37). Each one plays the automatic steps
// on and stops at the next decision, leaving it in state.phase.
namespace dwe::game::card_duel {

[[nodiscard]] inline std::uint8_t me(const DuelState& state) {
  return state.turnPlayer;
}

void beginTurn(DuelState& state, DuelEvents* events);
void checkHand(DuelState& state, DuelEvents* events);
void offerPlace(DuelState& state, DuelEvents* events);
void offerCharge(DuelState& state, DuelEvents* events);
void offerEvolveCard(DuelState& state, DuelEvents* events);
void resolveEvolveCard(DuelState& state, DuelEvents* events);
void offerEvolve(DuelState& state, DuelEvents* events);
void evolveWithCard(DuelState& state, CardRef card, DuelEvents* events);
void evolvePlain(DuelState& state, CardRef card, DuelEvents* events);
void beginBattle(DuelState& state, DuelEvents* events);
void chooseAttack(DuelState& state, std::uint8_t player, std::uint8_t attack, DuelEvents* events);
void offerSupport(DuelState& state, bool defender, DuelEvents* events);
void playSupport(DuelState& state, const Move& move, DuelEvents* events);
void endDuel(DuelState& state, std::uint8_t winner, DuelEndReason reason, DuelEvents* events);

// Applies a move already checked against legalMovesOf.
void applyMove(DuelState& state, const Move& move, DuelEvents* events);

[[nodiscard]] std::uint8_t pendingPlayer(const DuelState& state);
[[nodiscard]] std::vector<Move> legalMovesOf(const DuelState& state);

} // namespace dwe::game::card_duel
