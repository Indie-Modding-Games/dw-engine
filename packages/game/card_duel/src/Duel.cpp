#include <CardDuel.hpp>
#include <CoreMessage.hpp>

#include <algorithm>

#include "rules/Turn.hpp"
#include "rules/Zones.hpp"

namespace dwe::game::card_duel {

namespace {

core::Result<void> setUpSide(const CardDuelData& data, const DuelSide& side, PlayerState& player) {
  player.deck = side.deck;
  player.style = side.style;
  player.partners = side.partners;
  for (std::size_t i = 0; i < DeckSize; ++i) {
    player.cards[i] = data.card(side.deck[i]);
    if (player.cards[i] == nullptr) {
      return core::fail(core::formatMessage("a duel deck names card {}, which the duel data lacks",
                                            side.deck[i]));
    }
    player.zones.deck.set(i, static_cast<CardRef>(i));
  }
  return {};
}

} // namespace

core::Result<Duel> Duel::start(const CardDuelData& data, const DuelSetup& setup,
                               DuelEvents* events) {
  Duel duel;
  duel.setup_ = setup;
  DuelState& state = duel.state_;
  state.rules = setup.rules;
  state.rules.pointSlots = std::clamp<std::uint8_t>(state.rules.pointSlots, 1, MaxPointSlots);
  state.random = ruleset::Random{setup.seed};
  for (std::uint8_t i = 0; i < 2; ++i) {
    if (auto ready = setUpSide(data, setup.sides[i], state.player(i)); !ready) {
      return std::unexpected(ready.error());
    }
    state.player(i).zones.points = CardRow{state.rules.pointSlots};
  }
  state.turnPlayer =
      setup.firstPlayer.value_or(static_cast<std::uint8_t>(state.random.below(2))) & 1U;
  for (std::uint8_t i = 0; i < 2; ++i) {
    state.player(i).zones.deck.shuffle(state.rules.openingShufflePasses, state.random);
    emit(events, EventKind::Shuffled, i);
  }
  beginTurn(state, events);
  return duel;
}

core::Result<Duel> Duel::replay(const CardDuelData& data, const DuelSetup& setup,
                                std::span<const Move> moves) {
  auto duel = start(data, setup);
  if (!duel) {
    return duel;
  }
  for (const Move& move : moves) {
    if (auto applied = duel->apply(move); !applied) {
      return std::unexpected(applied.error());
    }
  }
  return duel;
}

core::Result<DuelEvents> Duel::apply(const Move& move) {
  const std::vector<Move> legal = legalMoves();
  if (std::ranges::find(legal, move) == legal.end()) {
    return core::fail(core::formatMessage("move {} of player {} is not legal now",
                                          static_cast<int>(move.kind),
                                          static_cast<int>(move.player)));
  }
  DuelEvents events;
  applyMove(state_, move, &events);
  moves_.push_back(move);
  return events;
}

std::vector<Move> Duel::legalMoves() const {
  return legalMovesOf(state_);
}

PendingDecision Duel::pending() const {
  return {.phase = state_.phase, .player = pendingPlayer(state_)};
}

} // namespace dwe::game::card_duel
