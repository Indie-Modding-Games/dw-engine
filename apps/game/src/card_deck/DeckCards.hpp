#pragma once

#include <CardDeck.hpp>

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <vector>

namespace dwe::app {

enum class DeckOrder : std::uint8_t { Hp, Attack, Level, Number };
inline constexpr std::size_t DeckOrders = 4;

// Which of the cards owned show; with no type and no support asked for, all of them.
struct DeckFilters {
  std::array<bool, game::card_duel::SpecialtyCount> types{};
  // Option and evolve cards.
  bool support = false;
  std::optional<game::card_duel::Level> level;
  DeckOrder order = DeckOrder::Hp;
};

// The cards owned that pass the filters, in their order: creatures, options, evolve cards.
[[nodiscard]] std::vector<game::card_duel::CardId>
collectionCards(const game::card_duel::DeckRulebook& book, const DeckFilters& filters);

// A deck as it is laid out, each card once: its creatures from the first level up, then the rest,
// with the cards the pack lacks at the end.
struct DeckStacks {
  std::vector<game::card_duel::CardId> creatures;
  std::vector<game::card_duel::CardId> support;

  [[nodiscard]] std::size_t count() const { return creatures.size() + support.size(); }
  [[nodiscard]] game::card_duel::CardId at(std::size_t stack) const;
  // The stacks of a row, as few as keep every card whole in the room of the deck.
  [[nodiscard]] std::size_t columns() const;
};
[[nodiscard]] DeckStacks deckStacks(const game::card_duel::CardDuelData& data,
                                    const game::card_duel::CardCounts& deck);

// The stack an arrow leads to from another one; nothing past the edge. The rows of creatures end
// before the ones of the rest begin.
[[nodiscard]] std::optional<std::size_t> stackBeside(const DeckStacks& stacks, std::size_t from,
                                                     int across, int down);

} // namespace dwe::app
