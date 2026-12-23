#pragma once

#include <CardMarketRules.hpp>

#include <cstdint>
#include <map>
#include <optional>
#include <vector>

// The player's cards seen as a collection: how much of it there is, its steps and the spares.
namespace dwe::game::card_market {

using OwnedCards = std::map<CardId, std::uint8_t>;

struct Progress {
  std::int32_t owned = 0;
  std::int32_t total = 0;

  [[nodiscard]] bool done() const { return owned >= total; }
  [[nodiscard]] std::int32_t missing() const { return total - owned; }
  bool operator==(const Progress&) const = default;
};

[[nodiscard]] std::int32_t copiesOf(const OwnedCards& owned, CardId card);

// The different cards held of a set's rarity, of a set and of all the sets.
[[nodiscard]] Progress rarityProgress(const CardSet& set, Rarity rarity, const OwnedCards& owned);
[[nodiscard]] Progress setProgress(const CardSet& set, const OwnedCards& owned);
// How many cards of all the sets a pack draws from the player has.
[[nodiscard]] Progress packProgress(const CardMarketRules& rules, const PackDef& pack,
                                    const OwnedCards& owned);
[[nodiscard]] Progress albumProgress(const CardMarketRules& rules, const OwnedCards& owned);
[[nodiscard]] Progress stepProgress(const CardMarketRules& rules, const AlbumStep& step,
                                    const OwnedCards& owned);

// A card's place in its set as the album lists it, the best rarity first: 1 the first, 0 for a card
// of another set.
[[nodiscard]] std::int32_t placeIn(const CardSet& set, CardId card);

// The pack a step gives: its own, or that of the set the player has the fewest cards of, other
// than the step's; nothing for a step without packs.
[[nodiscard]] std::optional<std::size_t> prizePack(const CardMarketRules& rules,
                                                   const AlbumStep& step, const OwnedCards& owned);

// The copies past the ones a deck can use.
struct SpareCopies {
  CardId card = 0;
  Rarity rarity = Rarity::C;
  std::int32_t count = 0;

  bool operator==(const SpareCopies&) const = default;
};

// The spares of every card, set by set and the common ones first.
[[nodiscard]] std::vector<SpareCopies> spareCopies(const CardMarketRules& rules,
                                                   const OwnedCards& owned);

} // namespace dwe::game::card_market
