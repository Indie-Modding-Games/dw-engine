#include "CardSpares.hpp"

#include <CardMarketAlbum.hpp>
#include <InventoryCards.hpp>

#include <algorithm>

namespace dwe::app {
namespace {

namespace market = game::card_market;

} // namespace

void CardSpares::gather(const session::CardMarket& market, const session::CardShop* originals) {
  rows_.clear();
  cursor_ = 0;
  top_ = 0;
  focus_ = SpareFocus::Cards;
  for (const market::SpareCopies& spare :
       market::spareCopies(market.rules(), market.collection().owned())) {
    rows_.push_back(
        {.card = spare.card,
         .original = false,
         .rarity = spare.rarity,
         .copies = market::copiesOf(market.collection().owned(), spare.card),
         .count = spare.count,
         .bits = spare.count * market.rules().spares.bits.at(market::indexOf(spare.rarity)),
         .marked = false});
  }
  if (originals == nullptr || !originals->available()) {
    return;
  }
  const session::CardCounter& counter = originals->counter();
  for (const auto& entry : counter.cards().table().cards) {
    const std::int32_t copies = counter.cards().copies(entry.index);
    const auto price = counter.sellPrice(entry.index);
    if (copies > 1 && price && *price > 0) {
      rows_.push_back({.card = entry.index,
                       .original = true,
                       .rarity = session::packRarity(entry.rarity),
                       .copies = copies,
                       .count = copies - 1,
                       .bits = *price * (copies - 1),
                       .marked = false});
    }
  }
}

void CardSpares::move(int columns, int rows) {
  if (focus_ != SpareFocus::Cards) {
    if (rows != 0) {
      focus_ = focus_ == SpareFocus::Bits ? SpareFocus::Points : SpareFocus::Bits;
    } else if (columns < 0 && !rows_.empty()) {
      focus_ = SpareFocus::Cards;
    }
    return;
  }
  const bool edge =
      rows_.empty() || cursor_ % Columns == Columns - 1 || cursor_ + 1 == rows_.size();
  if (columns > 0 && edge) {
    focus_ = SpareFocus::Bits;
    return;
  }
  const auto last = static_cast<int>(rows_.size()) - 1;
  const int wanted = static_cast<int>(cursor_) + columns + (rows * static_cast<int>(Columns));
  if (last >= 0 && wanted >= 0) {
    cursor_ = static_cast<std::size_t>(std::min(wanted, last));
    follow();
  }
}

void CardSpares::place(std::size_t shown) {
  if (top_ + shown < rows_.size()) {
    cursor_ = top_ + shown;
    focus_ = SpareFocus::Cards;
  }
}

void CardSpares::follow() {
  while (cursor_ < top_) {
    top_ -= Columns;
  }
  while (cursor_ >= top_ + Shown) {
    top_ += Columns;
  }
}

void CardSpares::mark() {
  if (cursor_ < rows_.size()) {
    rows_[cursor_].marked = !rows_[cursor_].marked;
  }
}

void CardSpares::markAll() {
  const bool all = std::ranges::all_of(rows_, &SpareRow::marked);
  for (SpareRow& row : rows_) {
    row.marked = !all;
  }
}

std::map<market::CardId, std::int32_t> CardSpares::markedDuelCards() const {
  std::map<market::CardId, std::int32_t> cards;
  for (const SpareRow& row : rows_) {
    if (row.marked && !row.original) {
      cards[static_cast<market::CardId>(row.card)] = row.count;
    }
  }
  return cards;
}

SpareSum CardSpares::sum(const session::CardMarket& market) const {
  SpareSum sum;
  for (const SpareRow& row : rows_) {
    if (row.marked) {
      sum.counts.at(market::indexOf(row.rarity)) += row.count;
      sum.bits.at(market::indexOf(row.rarity)) += row.bits;
      sum.marked += row.count;
      sum.sum += row.bits;
    }
  }
  sum.points = market.counter().worth(markedDuelCards(), session::SpareTrade::Points);
  return sum;
}

bool CardSpares::trade(session::CardMarket& market, session::CardShop* originals,
                       session::SpareTrade trade) const {
  bool traded = market.counter().trade(markedDuelCards(), trade);
  if (trade == session::SpareTrade::Bits && originals != nullptr) {
    for (const SpareRow& row : rows_) {
      if (row.marked && row.original) {
        traded = originals->counter().sell(row.card, row.count) || traded;
      }
    }
  }
  return traded;
}

} // namespace dwe::app
