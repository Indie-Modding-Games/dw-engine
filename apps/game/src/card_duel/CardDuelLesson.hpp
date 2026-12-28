#pragma once

#include <CardLesson.hpp>

#include <cstddef>
#include <optional>
#include <string_view>

#include "CardDuelPlay.hpp"

namespace dwe::app {

// The lesson over a duel against the computer: the line said now and the only moves it lets
// through. Pages, questions and whatever no line speaks of are the duel's as always, so a duel that
// leaves the script goes on without its missed lines.
class CardDuelLesson {
public:
  explicit CardDuelLesson(game::card_duel::CardLesson script);

  // Finds the line of the duel as it stands, with the cursor on the card it asks for.
  void follow(CardDuelPlay& play);
  // The duel's action for a button pressed with a line on: empty when the line took it or does not
  // allow it.
  [[nodiscard]] std::string_view take(std::string_view action);

  // The line said now, if any, its step (1 for the first) and how many there are.
  [[nodiscard]] const game::card_duel::LessonStep* told() const;
  [[nodiscard]] std::size_t step() const { return at_ + 1; }
  [[nodiscard]] std::size_t steps() const { return script_.steps.size(); }

private:
  [[nodiscard]] std::string_view takeMove(std::string_view action);

  game::card_duel::CardLesson script_;
  game::card_duel::LessonStep ending_;
  std::size_t at_ = 0;
  // The hand's card the line asks for.
  std::optional<std::int8_t> slot_;
  bool telling_ = false;
  bool over_ = false;
};

} // namespace dwe::app
