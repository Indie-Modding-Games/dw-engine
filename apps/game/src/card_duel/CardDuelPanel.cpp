#include "CardDuelPanel.hpp"

#include <algorithm>
#include <array>
#include <span>
#include <utility>

#include "CardDuelCommand.hpp"

namespace dwe::app {
namespace {

constexpr std::array<std::string_view, 4> ClosingActions{"view", "menu", "confirm", "cancel"};
constexpr std::string_view EntryVerb = "entry";
// Top to bottom, with How to play and without it.
constexpr std::array<std::size_t, CardDuelMenuEntries> GuideOrder{0, 1, 3, 2};
constexpr std::array<std::size_t, CardDuelMenuEntries - 1> PlainOrder{0, 1, 2};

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
  const std::span<const std::size_t> order =
      guide ? std::span<const std::size_t>{GuideOrder} : std::span<const std::size_t>{PlainOrder};
  const CardDuelCommand command = parseCardDuelCommand(action);
  const bool clicked = command.verb == EntryVerb && command.slot >= 0 &&
                       command.slot < static_cast<int>(order.size());
  if (action == "cancel") {
    open = false;
  } else if (action == "confirm" || clicked) {
    open = false;
    return static_cast<CardDuelMenuEntry>(clicked ? command.slot : static_cast<int>(cursor));
  }
  const auto row = static_cast<std::size_t>(std::ranges::find(order, cursor) - order.begin());
  cursor = order[stepCursor(row, arrowStep(action), order.size())];
  return std::nullopt;
}

} // namespace dwe::app
