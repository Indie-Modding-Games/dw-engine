#pragma once

#include <cstddef>
#include <string_view>

namespace dwe::app {

// What a button asks for: "attack:1" is the verb attack on slot 1.
struct CardDuelCommand {
  std::string_view verb;
  int slot = -1;
};
[[nodiscard]] CardDuelCommand parseCardDuelCommand(std::string_view action);

// The cursor moved by step over count choices, round the ends.
[[nodiscard]] std::size_t stepCursor(std::size_t cursor, int step, std::size_t count);

// Which way an arrow goes along a row: -1 for left and up, 1 for right and down, 0 for no arrow.
[[nodiscard]] int arrowStep(std::string_view action);

} // namespace dwe::app
