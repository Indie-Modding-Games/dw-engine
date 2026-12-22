#include "CardDuelSight.hpp"

#include <algorithm>
#include <array>
#include <span>

namespace dwe::app {
namespace {

namespace duel = game::card_duel;

constexpr std::uint8_t Sides = 2;

} // namespace

std::vector<CardDuelSeen> cardsInView(const CardDuelPlay& play) {
  std::vector<CardDuelSeen> seen;
  const duel::DuelState* board = play.board();
  if (board == nullptr) {
    return seen;
  }
  const std::uint8_t human = play.match()->human();
  const auto add = [&](CardDuelZone zone, std::uint8_t side, std::span<const duel::CardRef> refs) {
    const auto player = static_cast<std::uint8_t>(human ^ side);
    for (std::size_t slot = 0; slot < refs.size(); ++slot) {
      if (refs[slot] != duel::NoCard) {
        seen.push_back({.zone = zone,
                        .side = side,
                        .slot = static_cast<std::int8_t>(slot),
                        .card = cardIdOf(*board, player, refs[slot])});
      }
    }
  };
  const auto one = [&](CardDuelZone zone, std::uint8_t side, duel::CardRef ref) {
    add(zone, side, std::array{ref});
  };
  const auto each = [&](auto&& put) {
    for (std::uint8_t side = 0; side < Sides; ++side) {
      put(side, board->player(human ^ side));
    }
  };
  add(CardDuelZone::Hand, 0, board->player(human).zones.hand.slots());
  each([&](std::uint8_t side, const duel::PlayerState& player) {
    one(CardDuelZone::Active, side, player.active());
  });
  each([&](std::uint8_t side, const duel::PlayerState& player) {
    one(CardDuelZone::Played, side, player.zones.played);
  });
  each([&](std::uint8_t side, const duel::PlayerState& player) {
    add(CardDuelZone::Points, side, player.zones.points.slots());
  });
  each([&](std::uint8_t side, const duel::PlayerState& player) {
    const auto stack = player.zones.stack.slots();
    const auto top = std::ranges::find(stack, player.active());
    if (top != stack.end()) {
      add(CardDuelZone::Stack, side,
          stack.subspan(static_cast<std::size_t>(top - stack.begin()) + 1));
    }
  });
  each([&](std::uint8_t side, const duel::PlayerState& player) {
    one(CardDuelZone::Discard, side, player.zones.discard.top());
  });
  return seen;
}

std::optional<std::size_t> findInView(const std::vector<CardDuelSeen>& cards, std::string_view zone,
                                      int side) {
  const auto found = std::ranges::find_if(cards, [&](const CardDuelSeen& card) {
    return cardDuelZoneName(card.zone) == zone && card.side == side;
  });
  return found == cards.end() ? std::nullopt
                              : std::optional{static_cast<std::size_t>(found - cards.begin())};
}

std::string_view cardDuelZoneName(CardDuelZone zone) {
  constexpr std::array<std::string_view, 6> Names{"hand",   "active", "played",
                                                  "points", "stack",  "discard"};
  return Names.at(static_cast<std::size_t>(zone));
}

} // namespace dwe::app
