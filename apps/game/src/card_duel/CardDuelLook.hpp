#pragma once

#include <CardDuelCards.hpp>
#include <CardDuelMatch.hpp>
#include <CardDuelMusic.hpp>

#include <array>
#include <optional>
#include <set>
#include <string>
#include <vector>

#include "CardDuelActors.hpp"

namespace dwe::assets {
class VirtualFileSystem;
}

namespace dwe::app {

// A duellist's place at the table: the name of its cards' back and its portrait, empty without one.
struct CardDuelSeatLook {
  std::string back;
  std::string portrait;
};

// What a duel's table plays: its track and the two endings, as assets (empty: silence).
struct CardTableScore {
  game::card_duel::DuelTrack track;
  std::string won;
  std::string lost;
};

// Where the card pack's pictures are, or empty for the ones it lacks: the cards then show a plain
// frame, the table its own and the duellists no portrait.
struct CardDuelLook {
  // The small pictures' folder; a card's is its three-digit number.
  std::string art;
  // The cards that have an illustration of their own.
  std::set<game::card_duel::CardId> illustrated;
  std::string table;
  std::array<CardDuelSeatLook, 2> seats;
  // The cards How to play shows (CardDuelRules::guide).
  std::vector<game::card_duel::CardId> guide;
  CardTableScore music;
  // Who stands on the table, for a table that has figures, and once they are live, their pictures
  // (the player's, the rival's).
  std::optional<CardDuelCast> cast;
  std::optional<std::array<CardDuelFigureView, 2>> figures;

  // A card's picture, the illustration before the small one; empty for none.
  [[nodiscard]] std::string pictureOf(game::card_duel::CardId card) const;
};

// The look of a deck shown card by card, and of a duel with its two seats (0 the player).
[[nodiscard]] CardDuelLook cardDuelLook(const assets::VirtualFileSystem& files,
                                        const game::card_duel::CardDuelData& data);
[[nodiscard]] CardDuelLook cardDuelLook(const assets::VirtualFileSystem& files,
                                        const game::card_duel::CardDuelData& data,
                                        const game::card_duel::MatchSetup& setup);

} // namespace dwe::app
