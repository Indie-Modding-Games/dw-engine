#include "Evolve.hpp"
#include "Turn.hpp"

namespace dwe::game::card_duel {

namespace {

void addHandMoves(std::vector<Move>& moves, const PlayerState& self, std::uint8_t player,
                  MoveKind kind, auto&& wanted) {
  for (const CardRef card : self.zones.hand.slots()) {
    if (card != NoCard && wanted(card)) {
      moves.push_back({.kind = kind, .player = player, .index = card});
    }
  }
}

void addKind(std::vector<Move>& moves, const PlayerState& self, std::uint8_t player, MoveKind move,
             CardKind kind) {
  addHandMoves(moves, self, player, move,
               [&](CardRef card) { return self.card(card).kind == kind; });
}

void addSupportMoves(std::vector<Move>& moves, const PlayerState& self, std::uint8_t player) {
  addHandMoves(moves, self, player, MoveKind::Support,
               [&](CardRef card) { return self.card(card).kind != CardKind::Evolve; });
  if (self.zones.deck.count() != 0) {
    moves.push_back({.kind = MoveKind::SupportFromDeck, .player = player, .index = NoCard});
  }
  moves.push_back({.kind = MoveKind::Skip, .player = player, .index = NoCard});
}

void addAttackMoves(std::vector<Move>& moves, const DuelState& state) {
  for (std::uint8_t player = 0; player < 2; ++player) {
    if (state.player(player).fighter.attackChoice != NoAttack) {
      continue;
    }
    for (std::uint8_t attack = 0; attack < AttackCount; ++attack) {
      moves.push_back(
          {.kind = MoveKind::Attack, .player = player, .index = static_cast<std::int8_t>(attack)});
    }
  }
}

void addEvolveMoves(std::vector<Move>& moves, const DuelState& state, std::uint8_t player) {
  addHandMoves(moves, state.player(player), player, MoveKind::Evolve,
               [&](CardRef card) { return canEvolveInto(state, player, card); });
}

} // namespace

std::uint8_t pendingPlayer(const DuelState& state) {
  switch (state.phase) {
  case Phase::DefenderSupport:
    return state.turnPlayer ^ 1U;
  case Phase::Attack:
    return state.player(state.turnPlayer).fighter.attackChoice == NoAttack ? state.turnPlayer
                                                                           : state.turnPlayer ^ 1U;
  default:
    return state.turnPlayer;
  }
}

std::vector<Move> legalMovesOf(const DuelState& state) {
  std::vector<Move> moves;
  const std::uint8_t player = pendingPlayer(state);
  const PlayerState& self = state.player(player);
  const Move skip{.kind = MoveKind::Skip, .player = player, .index = NoCard};
  switch (state.phase) {
  case Phase::Redraw:
    moves.push_back({.kind = MoveKind::KeepHand, .player = player, .index = NoCard});
    moves.push_back({.kind = MoveKind::Redraw, .player = player, .index = NoCard});
    break;
  case Phase::Place:
    addKind(moves, self, player, MoveKind::Place, CardKind::Creature);
    break;
  case Phase::ChargePoints:
    addKind(moves, self, player, MoveKind::ChargePoints, CardKind::Creature);
    moves.push_back(skip);
    break;
  case Phase::PlayEvolveCard:
    addKind(moves, self, player, MoveKind::PlayEvolveCard, CardKind::Evolve);
    moves.push_back(skip);
    break;
  case Phase::EvolveTarget:
    addEvolveMoves(moves, state, player);
    moves.push_back({.kind = MoveKind::CancelEvolveCard, .player = player, .index = NoCard});
    moves.push_back(skip);
    break;
  case Phase::Evolve:
    addEvolveMoves(moves, state, player);
    moves.push_back(skip);
    break;
  case Phase::Attack:
    addAttackMoves(moves, state);
    break;
  case Phase::DefenderSupport:
  case Phase::AttackerSupport:
    addSupportMoves(moves, self, player);
    break;
  case Phase::Over:
    break;
  }
  return moves;
}

} // namespace dwe::game::card_duel
