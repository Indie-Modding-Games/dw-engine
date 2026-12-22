#pragma once

#include <cstdint>
#include <optional>
#include <string_view>

namespace dwe::app {

// The yes or no question over the table, with the cursor on one of the two answers.
enum class CardDuelAsk : std::uint8_t { None, Leave, EndStage, Redraw };

struct CardDuelQuestion {
  CardDuelAsk asked = CardDuelAsk::None;
  bool yes = true;

  // Asks it, with the cursor on yes unless it loses the duel.
  void ask(CardDuelAsk question);
  // What an action settles: the question on a yes, None on a no, nothing while it stays open.
  std::optional<CardDuelAsk> answer(std::string_view action);
};

} // namespace dwe::app
