#pragma once

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string_view>
#include <vector>

#include "CardDuelPlay.hpp"

namespace dwe::app {

enum class CardDuelZone : std::uint8_t { Hand, Active, Played, Points, Stack, Discard };

// A card the player can see on the table: whose (0 the player, 1 the computer), where, and its id.
struct CardDuelSeen {
  CardDuelZone zone = CardDuelZone::Hand;
  std::uint8_t side = 0;
  std::int8_t slot = 0;
  std::int32_t card = -1;
};

// Every card in view, in the order the card panel turns them: the hand, the creatures, the cards
// played, the points, the creatures below and the discard piles' tops.
[[nodiscard]] std::vector<CardDuelSeen> cardsInView(const CardDuelPlay& play);

// Where the first card of a zone is in that list: "active", "discard"... of a side.
[[nodiscard]] std::optional<std::size_t> findInView(const std::vector<CardDuelSeen>& cards,
                                                    std::string_view zone, int side);

[[nodiscard]] std::string_view cardDuelZoneName(CardDuelZone zone);

} // namespace dwe::app
