#pragma once

#include <CardDuelState.hpp>

#include <cstdint>

// Which creature cards the active creature can evolve into (kaw_battle_sim.c).
namespace dwe::game::card_duel {

// The points that the evolve card that adds points counts for.
inline constexpr std::int32_t PlusPointsBonus = 20;

// The evolve card the player has in play, if any.
[[nodiscard]] const CardDef* playedEvolveCard(const DuelState& state, std::uint8_t player);

// True when the hand card `card` is a valid evolve target now.
[[nodiscard]] bool canEvolveInto(const DuelState& state, std::uint8_t player, CardRef card);

// True when some evolve is possible: the played evolve card's own effect or a hand card.
[[nodiscard]] bool canEvolveAtAll(const DuelState& state, std::uint8_t player);

} // namespace dwe::game::card_duel
