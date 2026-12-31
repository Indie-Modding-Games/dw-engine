#pragma once

#include <CardDuelFigures.hpp>

#include <array>
#include <cstddef>
#include <optional>
#include <string>
#include <string_view>

namespace dwe::app {

// The creatures of a duel's table and how they act.
struct CardDuelCast {
  game::card_duel::FigureActs acts;
  game::card_duel::FigureTable table;
  std::array<std::optional<game::card_duel::FigureCreature>, 2> creatures;
};

// Where the UI draws a figure: its texture, and the left, top, right and bottom of the place it has
// on a table of 1920 x 1080.
struct CardDuelFigureView {
  std::string texture;
  glm::vec4 place{0.0F};
};

// Whoever draws the two creatures live and has them act out the duel (figures/DuelFigures.hpp).
class CardDuelActors {
public:
  CardDuelActors() = default;
  CardDuelActors(const CardDuelActors&) = delete;
  CardDuelActors& operator=(const CardDuelActors&) = delete;
  CardDuelActors(CardDuelActors&&) = delete;
  CardDuelActors& operator=(CardDuelActors&&) = delete;
  virtual ~CardDuelActors() = default;

  // Gets the figures of a table ready: the player's and the rival's, or nothing when one of them
  // cannot be shown. They are drawn from show() on.
  virtual std::optional<std::array<CardDuelFigureView, 2>> open(const CardDuelCast& figures) = 0;
  virtual void show() = 0;
  // Something happens to a side (0 the player) that many seconds from now.
  virtual void happens(std::string_view event, std::size_t side, double seconds) = 0;
  virtual void close() = 0;
};

} // namespace dwe::app
