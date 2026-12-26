#pragma once

#include <CoreError.hpp>

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace dwe::ruleset {
struct Section;
}

// rules/<id>/card_market.yaml: the packs of duel cards, who sells them, what their cards are worth
// and the collection's prizes (docs/modules/game/card_market.md).
namespace dwe::game::card_market {

inline constexpr std::string_view CardMarketSectionName = "card_market";

using CardId = std::uint16_t;

enum class Rarity : std::uint8_t { C, R, S, Ss };
inline constexpr std::size_t Rarities = 4;
inline constexpr std::array<std::string_view, Rarities> RarityNames{"c", "r", "s", "ss"};

inline constexpr std::int32_t Percent = 100;

// A number for each rarity: percents, prices or counts.
using PerRarity = std::array<std::int32_t, Rarities>;

[[nodiscard]] constexpr std::size_t indexOf(Rarity rarity) {
  return static_cast<std::size_t>(rarity);
}

struct CardSet {
  std::string id;
  std::array<std::vector<CardId>, Rarities> cards;
  // Whether its cards can be chosen for points.
  bool exchanged = true;

  [[nodiscard]] const std::vector<CardId>& of(Rarity rarity) const {
    return cards.at(indexOf(rarity));
  }
  [[nodiscard]] std::size_t size() const;
};

// Some cards of a pack that roll alike: how likely each rarity is, in percent.
struct PackSlot {
  std::int32_t count = 0;
  // Only creatures come out.
  bool creature = false;
  PerRarity odds{};
};

// When luck helps: an S within `sWithin` packs; from pack `ssRisesFrom` without an SS each pack
// adds `ssStep` percent, and pack `ssSureAt` has one. `featured` percent of the SS are the
// featured card, and after another one the next is.
struct PackPity {
  std::int32_t sWithin = 0;
  std::int32_t ssRisesFrom = 0;
  std::int32_t ssStep = 0;
  std::int32_t ssSureAt = 0;
  std::int32_t featured = 0;
};

// How a pack rolls: its plain slots, then the last card, an SS, an S or else an R creature.
struct PackRoll {
  std::string id;
  std::vector<PackSlot> slots;
  std::int32_t lastS = 0;
  std::int32_t lastSs = 0;
  std::optional<PackPity> pity;
  // One card in this many is shiny; 0 for none.
  std::int32_t shinyOneIn = 0;

  // The cards of a pack.
  [[nodiscard]] std::int32_t size() const;
};

struct PackBox {
  std::int32_t packs = 0;
  std::int32_t price = 0;
};

struct PackDef {
  std::string id;
  // The original's own cards, rolled as the cards section says (`roll` and `sets` are unused);
  // the last `alwaysNew` cards are ones the player never had.
  bool original = false;
  std::int32_t alwaysNew = 0;
  // Indices of the rolls and of the sets it draws from.
  std::size_t roll = 0;
  std::vector<std::size_t> sets;
  // 0 when it is never sold.
  std::int32_t price = 0;
  std::optional<PackBox> box;
  // One is won each time the player wins this many duels at the hardest level; 0 for none.
  std::int32_t duelWins = 0;
};

struct ShopPack {
  std::size_t pack = 0;
  std::int32_t price = 0;
  std::optional<PackBox> box;
};

// A shop by the number the story opens it with; `map` is where a script that knows no number is.
struct ShopDef {
  std::int32_t id = 0;
  std::string map;
  // It gives chosen cards for points instead of selling packs.
  bool exchange = false;
  std::vector<ShopPack> packs;
};

// The packs a shop has at most, and how many more come each day.
struct PackShelf {
  std::int32_t size = 0;
  std::int32_t perDay = 0;
};

// Copies past `keep` are spares, and what one is worth by rarity.
struct SpareRules {
  std::int32_t keep = 0;
  PerRarity bits{};
  PerRarity points{};
};

// Someone in the story who takes a spare copy of each of some cards, by the number of its script.
struct CollectorDef {
  std::int32_t id = 0;
  std::vector<CardId> takes;
  // What it gives; neither when the script does.
  std::int32_t bits = 0;
  std::optional<CardId> card;
  // The days until it takes more; 0 for none.
  std::int32_t days = 0;
};

// What a step of the collection gives.
struct AlbumPrize {
  std::string back;
  std::string table;
  // Free packs: of a pack, or of the player's emptiest set when `packOfAnother`.
  std::optional<std::size_t> pack;
  bool packOfAnother = false;
  std::int32_t packs = 0;
  // A shiny card of this rarity, of the player's choice.
  std::optional<Rarity> shiny;
};

// A step: a whole set, or this many different cards.
struct AlbumStep {
  std::string id;
  std::optional<std::size_t> set;
  std::int32_t cards = 0;
  AlbumPrize prize;
};

struct CardMarketRules {
  std::vector<CardSet> sets;
  std::vector<PackRoll> rolls;
  std::vector<PackDef> packs;
  std::vector<ShopDef> shops;
  // Without it the shops never run out.
  std::optional<PackShelf> shelf;
  SpareRules spares;
  // The points a chosen card costs, by rarity.
  PerRarity exchange{};
  std::vector<CollectorDef> collectors;
  // The packs whose last cards the menu remembers.
  std::int32_t history = 0;
  std::vector<AlbumStep> album;

  [[nodiscard]] const ShopDef* shop(std::int32_t id) const;
  [[nodiscard]] const ShopDef* shopAt(std::string_view map) const;
  [[nodiscard]] const CollectorDef* collector(std::int32_t id) const;
  [[nodiscard]] std::optional<std::size_t> packNumber(std::string_view id) const;
  [[nodiscard]] std::optional<std::size_t> setNumber(std::string_view id) const;
  // The set and rarity of a card; nothing for a card in no set.
  [[nodiscard]] std::optional<std::size_t> setOf(CardId card) const;
  [[nodiscard]] std::optional<Rarity> rarityOf(CardId card) const;
  [[nodiscard]] std::size_t cardCount() const;
};

[[nodiscard]] core::Result<CardMarketRules> parseCardMarketRules(const ruleset::Section& section);

} // namespace dwe::game::card_market
