#include "CardPicker.hpp"

#include <algorithm>
#include <optional>

namespace dwe::app {

namespace duel = game::card_duel;

namespace {

// The level filter's next answer: every level, armor last, and then all of them.
std::optional<duel::Level> nextLevel(std::optional<duel::Level> level) {
  using enum duel::Level;
  if (!level) {
    return First;
  }
  switch (*level) {
  case First:
    return Second;
  case Second:
    return Third;
  case Third:
    return Armor;
  case Armor:
    return std::nullopt;
  }
  return std::nullopt;
}

} // namespace

void CardPicker::filter() {
  menu_.cards_ = collectionCards(*menu_.book_, page_.filters);
  chooseCard(0);
}

void CardPicker::chooseCard(std::size_t card) {
  page_.card = menu_.cards_.empty() ? 0 : std::min(card, menu_.cards_.size() - 1);
  const std::size_t row = page_.card / CardColumns;
  const std::size_t rows = CardsShown / CardColumns;
  const std::size_t first = page_.firstCard / CardColumns;
  page_.firstCard = std::clamp(first, row + 1 > rows ? row + 1 - rows : 0, row) * CardColumns;
}

void CardPicker::turnPage(std::size_t firstCard) {
  const std::size_t place = page_.card - page_.firstCard;
  page_.firstCard = firstCard;
  chooseCard(firstCard + place);
}

void CardPicker::showCard(duel::CardId card) {
  if (!std::ranges::contains(menu_.cards_, card)) {
    page_.filters = {.types = {}, .support = false, .level = {}, .order = page_.filters.order};
    menu_.cards_ = collectionCards(*menu_.book_, page_.filters);
  }
  if (const auto found = std::ranges::find(menu_.cards_, card); found != menu_.cards_.end()) {
    page_.area = DeckArea::Cards;
    chooseCard(static_cast<std::size_t>(found - menu_.cards_.begin()));
  }
}

void CardPicker::pressFilter(std::size_t filter) {
  page_.filter = filter;
  DeckFilters& filters = page_.filters;
  if (filter < SupportFilter) {
    filters.types.at(filter) = !filters.types.at(filter);
  } else if (filter == SupportFilter) {
    filters.support = !filters.support;
  } else if (filter == LevelFilter) {
    filters.level = nextLevel(filters.level);
  } else {
    filters.order =
        static_cast<DeckOrder>((static_cast<std::size_t>(filters.order) + 1) % DeckOrders);
  }
  this->filter();
}

} // namespace dwe::app
