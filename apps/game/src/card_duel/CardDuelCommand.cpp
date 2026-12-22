#include "CardDuelCommand.hpp"

#include <charconv>

namespace dwe::app {
namespace {

constexpr char SlotMark = ':';

} // namespace

CardDuelCommand parseCardDuelCommand(std::string_view action) {
  const std::size_t mark = action.find(SlotMark);
  if (mark == std::string_view::npos) {
    return {.verb = action};
  }
  CardDuelCommand command{.verb = action.substr(0, mark)};
  const std::string_view slot = action.substr(mark + 1);
  std::from_chars(slot.data(), slot.data() + slot.size(), command.slot);
  return command;
}

std::size_t stepCursor(std::size_t cursor, int step, std::size_t count) {
  if (count == 0) {
    return cursor;
  }
  const auto size = static_cast<int>(count);
  const int moved = (static_cast<int>(cursor) + step) % size;
  return static_cast<std::size_t>(moved < 0 ? moved + size : moved);
}

int arrowStep(std::string_view action) {
  if (action == "left" || action == "up") {
    return -1;
  }
  return action == "right" || action == "down" ? 1 : 0;
}

} // namespace dwe::app
