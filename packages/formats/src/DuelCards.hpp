#pragma once

#include <CoreError.hpp>

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <string>
#include <string_view>
#include <vector>

// The card game's card table (CARD2.CDD) and preset decks (DECK2.DEK), as the US and EU releases
// lay them out (apps/docs/formats/card-duel.md).
namespace dwe::formats::duel {

enum class CardKind : std::uint8_t { Creature = 0, Option = 1, Evolve = 2 };

// The name of a kind in the pack's YAML: creature, option or evolve.
std::string_view cardKindName(CardKind kind);

// One value of an effect program: where it comes from (0 is the constant `value`) and its
// argument.
struct EffectOperand {
  std::int16_t source = 0;
  std::int16_t value = 0;

  bool operator==(const EffectOperand&) const = default;
};

// (o0 op[0] o1 op[1] o2) compare (o3 op[2] o4 op[3] o5), as the original evaluates it. The
// operators and the comparison are kept as the disc's bytes: a comparison past 5 is never true (one
// card holds 0xFF).
struct EffectCondition {
  std::array<EffectOperand, 6> operands{};
  std::array<std::uint8_t, 4> ops{};
  std::uint8_t compare = 0;

  bool operator==(const EffectCondition&) const = default;
};

// An action and its value, (o2 op[1] o1) op[0] o0.
struct EffectAction {
  std::uint8_t kind = 0;
  std::array<EffectOperand, 3> operands{};
  std::array<std::uint8_t, 2> ops{};

  bool operator==(const EffectAction&) const = default;
};

// The active conditions and actions of a card, in their order; inactive slots never run.
struct EffectProgram {
  std::vector<EffectCondition> conditions;
  std::vector<EffectAction> actions;
};

struct CardAttack {
  std::int16_t power = 0;
  std::string name;
};

// A card. The fields that a kind does not have stay zero.
struct Card {
  std::uint16_t id = 0;
  CardKind kind = CardKind::Creature;
  std::string name;
  // 0: never a prize; else matched against the prize packs' ranges.
  std::uint8_t rewardRank = 0;
  std::uint8_t specialty = 0;
  std::uint8_t level = 0;
  std::int8_t dpCost = 0;
  std::int8_t dpBonus = 0;
  std::int16_t hp = 0;
  std::array<CardAttack, 3> attacks{};
  std::int8_t crossEffect = 0;
  // The effect slot a creature's or an option's support takes.
  std::int8_t supportIcon = 0;
  // What an evolve card does.
  std::int8_t evolveEffect = 0;
  EffectProgram effect;
  // The 4 lines of the card's text, as written on the disc.
  std::array<std::string, 4> text{};
};

struct CardTable {
  std::vector<Card> cards;
  // What the reader did not understand: bytes it found set where it expected zero.
  std::vector<std::string> warnings;
};

inline constexpr std::string_view CardTableMagic = "0ACD";
inline constexpr std::size_t CreatureRecordSize = 0x13C;
inline constexpr std::size_t OptionRecordSize = 0xE2;
inline constexpr std::size_t EvolveRecordSize = 0x70;

// Reads CARD2.CDD: an 8-byte header with the counts, then the creature, option and evolve records.
// Card ids run in that order from 0.
core::Result<CardTable> readCardTable(std::span<const std::byte> bytes);

struct Deck {
  std::uint16_t index = 0;
  std::array<std::uint16_t, 30> cards{};
  std::string name;
  std::string owner;
  // The CPU's styles: placing, attacking, redrawing, supporting.
  std::array<std::uint8_t, 4> cpuStyle{};
  std::uint8_t stage = 0;
  std::uint8_t stageArg = 0;
  std::uint8_t prizePack = 0;
  std::uint8_t partnerArmor = 0;
};

struct DeckTable {
  std::vector<Deck> decks;
  std::vector<std::string> warnings;
};

inline constexpr std::string_view DeckTableMagic = "30KD";
inline constexpr std::size_t DeckRecordSize = 0x6E;

// Reads DECK2.DEK: an 8-byte header with the count, then the records.
core::Result<DeckTable> readDeckTable(std::span<const std::byte> bytes, std::size_t cardCount);

// A text of the card game as the pack keeps it: the inline icons (*a0, *e4...) become tags
// ({specialty:0}, {level:4}), braces are doubled and any byte that is not printable ASCII becomes
// {byte:XX}, so nothing is lost.
std::string taggedText(std::string_view raw);

} // namespace dwe::formats::duel
