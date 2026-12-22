#pragma once

#include <CardDuelEvents.hpp>
#include <CardDuelState.hpp>

#include <cstdint>

// The moves of cards between a player's zones (card_zones.c, kaw_hand.c).
namespace dwe::game::card_duel {

using PlayerIndex = std::uint8_t;

inline void emit(DuelEvents* events, EventKind kind, PlayerIndex player, CardRef card = NoCard,
                 std::int32_t value = 0) {
  if (events != nullptr) {
    events->push_back({.kind = kind, .player = player, .card = card, .value = value});
  }
}

CardRef drawToHand(DuelState& state, PlayerIndex player, DuelEvents* events);
void drawUntilFull(DuelState& state, PlayerIndex player, DuelEvents* events);
void redrawHand(DuelState& state, PlayerIndex player, DuelEvents* events, bool forced);
void discardCard(DuelState& state, PlayerIndex player, CardRef card, DuelEvents* events);
void discardStack(DuelState& state, PlayerIndex player, DuelEvents* events);
void discardPoints(DuelState& state, PlayerIndex player, DuelEvents* events);
void discardPlayed(DuelState& state, PlayerIndex player, DuelEvents* events);
bool placeActive(DuelState& state, PlayerIndex player, CardRef card);
bool placeFromHand(DuelState& state, PlayerIndex player, CardRef card, DuelEvents* events);
bool playFromHand(DuelState& state, PlayerIndex player, CardRef card);
bool playDeckTop(DuelState& state, PlayerIndex player);
void returnPlayedToHand(DuelState& state, PlayerIndex player);
bool chargePoints(DuelState& state, PlayerIndex player, CardRef card);
std::int32_t pointTotal(const DuelState& state, PlayerIndex player);
CardRef takePartnerCard(DuelState& state, PlayerIndex player);

} // namespace dwe::game::card_duel
