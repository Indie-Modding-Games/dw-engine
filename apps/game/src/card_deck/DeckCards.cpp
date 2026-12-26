#include "DeckCards.hpp"

#include <algorithm>
#include <functional>
#include <tuple>

namespace dwe::app {
namespace {

namespace duel = game::card_duel;

bool passes(const duel::CardDef& card, const DeckFilters& filters) {
  const bool anyType = std::ranges::contains(filters.types, true);
  if (card.kind != duel::CardKind::Creature) {
    return filters.support || (!anyType && !filters.level);
  }
  if (filters.level && *filters.level != card.creature.level) {
    return false;
  }
  return anyType ? filters.types.at(card.creature.specialty) : !filters.support;
}

std::int32_t strongestAttack(const duel::CreatureStats& creature) {
  return std::ranges::max(creature.attacks);
}

// Lower comes first.
using Place = std::tuple<std::uint8_t, std::int32_t, std::int32_t, duel::CardId>;

Place placeOf(const duel::CardDef& card, DeckOrder order) {
  const auto kind = static_cast<std::uint8_t>(card.kind);
  if (card.kind != duel::CardKind::Creature) {
    return {kind, 0, 0, card.id};
  }
  switch (order) {
  case DeckOrder::Hp:
    return {kind, -card.creature.hp, 0, card.id};
  case DeckOrder::Attack:
    return {kind, -strongestAttack(card.creature), 0, card.id};
  case DeckOrder::Level:
    return {kind, -static_cast<std::int32_t>(card.creature.level), -card.creature.hp, card.id};
  case DeckOrder::Number:
    return {kind, 0, 0, card.id};
  }
  return {kind, 0, 0, card.id};
}

struct Spot {
  std::size_t row;
  std::size_t column;
};

std::size_t rowsOf(std::size_t cards, std::size_t columns) {
  return (cards + columns - 1) / columns;
}

} // namespace

std::vector<duel::CardId> collectionCards(const duel::DeckRulebook& book,
                                          const DeckFilters& filters) {
  std::vector<const duel::CardDef*> cards;
  for (const auto& [id, copies] : book.owned()) {
    const duel::CardDef* card = copies > 0 ? book.data().card(id) : nullptr;
    if (card != nullptr && passes(*card, filters)) {
      cards.push_back(card);
    }
  }
  std::ranges::sort(cards, std::ranges::less{}, [&filters](const duel::CardDef* card) {
    return placeOf(*card, filters.order);
  });
  std::vector<duel::CardId> ids(cards.size());
  std::ranges::transform(cards, ids.begin(), &duel::CardDef::id);
  return ids;
}

duel::CardId DeckStacks::at(std::size_t stack) const {
  return stack < creatures.size() ? creatures[stack] : support.at(stack - creatures.size());
}

std::size_t DeckStacks::columns() const {
  // The rows that fit under one another for each number of columns: a whole card gets lower as
  // the row holds more of them.
  constexpr std::array<std::pair<std::size_t, std::size_t>, 4> Fits{
      {{6, 3}, {7, 4}, {8, 4}, {9, 5}}};
  constexpr std::size_t Most = 10;
  for (const auto& [columns, rows] : Fits) {
    if (rowsOf(creatures.size(), columns) + rowsOf(support.size(), columns) <= rows) {
      return columns;
    }
  }
  return Most;
}

DeckStacks deckStacks(const duel::CardDuelData& data, const duel::CardCounts& deck) {
  DeckStacks stacks;
  for (const auto& [id, copies] : deck) {
    const duel::CardDef* card = data.card(id);
    const bool creature = card != nullptr && card->kind == duel::CardKind::Creature;
    (creature ? stacks.creatures : stacks.support).push_back(id);
  }
  std::ranges::sort(stacks.creatures, std::ranges::less{}, [&data](duel::CardId id) {
    const duel::CreatureStats& creature = data.card(id)->creature;
    return std::tuple{creature.level, creature.specialty, -creature.hp, id};
  });
  std::ranges::sort(stacks.support, std::ranges::less{}, [&data](duel::CardId id) {
    const duel::CardDef* card = data.card(id);
    return std::tuple{card == nullptr, card != nullptr ? card->kind : duel::CardKind::Evolve, id};
  });
  return stacks;
}

std::optional<std::size_t> stackBeside(const DeckStacks& stacks, std::size_t from, int across,
                                       int down) {
  const std::size_t columns = stacks.columns();
  const std::size_t creatures = stacks.creatures.size();
  const std::size_t creatureRows = rowsOf(creatures, columns);
  const bool below = from >= creatures;
  const std::size_t inPart = below ? from - creatures : from;
  const Spot spot{.row = (below ? creatureRows : 0) + (inPart / columns),
                  .column = inPart % columns};
  const auto row = static_cast<std::ptrdiff_t>(spot.row) + down;
  const auto column = static_cast<std::ptrdiff_t>(spot.column) + across;
  const auto rows =
      static_cast<std::ptrdiff_t>(creatureRows + rowsOf(stacks.support.size(), columns));
  if (row < 0 || row >= rows || column < 0 || column >= static_cast<std::ptrdiff_t>(columns)) {
    return std::nullopt;
  }
  const bool toSupport = row >= static_cast<std::ptrdiff_t>(creatureRows);
  const std::size_t first = toSupport ? creatures : 0;
  const std::size_t size = toSupport ? stacks.support.size() : creatures;
  const auto rowInPart = static_cast<std::size_t>(row) - (toSupport ? creatureRows : 0);
  const std::size_t start = rowInPart * columns;
  const std::size_t last = std::min(start + columns, size) - 1;
  if (across > 0 && start + static_cast<std::size_t>(column) > last) {
    return std::nullopt;
  }
  return first + std::min(start + static_cast<std::size_t>(column), last);
}

} // namespace dwe::app
