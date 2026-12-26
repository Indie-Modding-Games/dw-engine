#pragma once

#include <CardDeck.hpp>

#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace dwe::game::card_duel {

struct NamedDeck {
  // Empty while the player has not named it: the screen shows its number.
  std::string name;
  CardCounts cards;
  bool operator==(const NamedDeck&) const = default;
};

// Why a change to the decks was refused.
enum class ShelfFault : std::uint8_t {
  None,
  // There is no such deck.
  NoDeck,
  // Every place for a deck is taken.
  Full,
  // The deck in use stays: another one has to be used first.
  InUse,
};

// The decks a player keeps and which one is in use. There is always a deck in use once the shelf
// has one.
class DeckShelf {
public:
  DeckShelf() = default;
  // Decks as they were kept; a place in use past the last deck means the first one.
  DeckShelf(std::vector<NamedDeck> decks, std::size_t inUse);

  [[nodiscard]] bool empty() const { return decks_.empty(); }
  [[nodiscard]] std::span<const NamedDeck> decks() const { return decks_; }
  [[nodiscard]] std::size_t inUse() const { return inUse_; }
  // The cards of a deck, to change them; nullptr without that deck.
  [[nodiscard]] CardCounts* cards(std::size_t deck);

  // Adds a deck at the end, and says where.
  std::optional<std::size_t> add(NamedDeck deck, const CardDeckRules& rules);
  // Adds a copy of a deck, its name included.
  std::optional<std::size_t> copy(std::size_t deck, const CardDeckRules& rules);
  ShelfFault remove(std::size_t deck);
  // The name without spaces around it, cut to the letters the rules allow.
  ShelfFault rename(std::size_t deck, std::string_view name, const CardDeckRules& rules);
  // Whether the deck can duel is DeckRulebook::check's answer, asked before.
  ShelfFault use(std::size_t deck);

  bool operator==(const DeckShelf&) const = default;

private:
  std::vector<NamedDeck> decks_;
  std::size_t inUse_ = 0;
};

// The first `count` letters of a UTF-8 text.
[[nodiscard]] std::string_view firstLetters(std::string_view text, std::size_t count);

} // namespace dwe::game::card_duel
