#include "CardDuelPanel.hpp"

#include <algorithm>
#include <array>
#include <utility>

#include "CardDuelCommand.hpp"

namespace dwe::app {
namespace {

constexpr std::array<std::string_view, 4> ClosingActions{"view", "menu", "confirm", "cancel"};
constexpr std::string_view EntryVerb = "entry";

} // namespace

void CardDuelPanel::open(std::vector<std::int32_t> cards, std::size_t index) {
  cards_ = std::move(cards);
  index_ = index;
  open_ = index_ < cards_.size();
}

void CardDuelPanel::act(std::string_view action) {
  if (std::ranges::contains(ClosingActions, action)) {
    open_ = false;
    return;
  }
  index_ = stepCursor(index_, arrowStep(action), cards_.size());
}

std::int32_t CardDuelPanel::card() const {
  return open_ ? cards_.at(index_) : -1;
}

std::optional<CardDuelMenuEntry> CardDuelMenu::act(std::string_view action) {
  const CardDuelCommand command = parseCardDuelCommand(action);
  const bool clicked = command.verb == EntryVerb && command.slot >= 0 &&
                       command.slot < static_cast<int>(CardDuelMenuEntries);
  if (action == "cancel") {
    open = false;
  } else if (action == "confirm" || clicked) {
    open = false;
    return static_cast<CardDuelMenuEntry>(clicked ? command.slot : static_cast<int>(cursor));
  }
  cursor = stepCursor(cursor, arrowStep(action), CardDuelMenuEntries);
  return std::nullopt;
}

} // namespace dwe::app
