#pragma once

#include <CardDuelCards.hpp>
#include <RulesetRandom.hpp>

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

// The state of a duel: each player's zones, the active creature's battle registers and the turn.
// Cards in the zones are a player's own deck positions (0 to 29); NoCard is an empty slot.
namespace dwe::game::card_duel {

using CardRef = std::int8_t;
inline constexpr CardRef NoCard = -1;
inline constexpr std::size_t HandSize = 4;
inline constexpr std::size_t StackSize = 3;
inline constexpr std::size_t MaxPointSlots = 9;
inline constexpr std::uint8_t NoAttack = 3;

// The rules a duel is played with; the defaults are the US disc's.
struct DuelRules {
  std::uint8_t pointSlots = 8;
  std::uint8_t winsNeeded = 3;
  std::int32_t pointCap = 90;
  std::int32_t statCap = 9990;
  std::int32_t openingShufflePasses = 600;
  std::int32_t effectShufflePasses = 300;
};

// A row of card slots with the disc's zone semantics: the top is the first filled slot, a card put
// on top fills the last empty slot before the filled ones.
class CardRow {
public:
  explicit CardRow(std::size_t size = 0);

  [[nodiscard]] std::size_t size() const { return size_; }
  [[nodiscard]] CardRef at(std::size_t slot) const { return slots_[slot]; }
  void set(std::size_t slot, CardRef card) { slots_[slot] = card; }
  [[nodiscard]] std::span<const CardRef> slots() const { return {slots_.data(), size_}; }
  [[nodiscard]] std::size_t count() const;
  [[nodiscard]] std::size_t emptyCount() const { return size_ - count(); }
  [[nodiscard]] bool contains(CardRef card) const;
  [[nodiscard]] CardRef top() const;
  CardRef takeTop();
  // Fills the last empty slot scanning from the end; false when the card is already there or the
  // row is full.
  bool putOnTop(CardRef card);
  // Fills the first empty slot; its index, or -1.
  int addToFirstFree(CardRef card);
  // Empties the card's slot; its index, or -1.
  int remove(CardRef card);
  // The disc's shuffle: `passes` rounds of swaps over the filled slots at the end of the row.
  void shuffle(std::int32_t passes, ruleset::Random& random);

private:
  std::array<CardRef, DeckSize> slots_{};
  std::size_t size_ = 0;
};

struct PlayerZones {
  CardRow deck{DeckSize};
  CardRow discard{DeckSize};
  CardRow hand{HandSize};
  CardRow points{MaxPointSlots};
  CardRow stack{StackSize};
  CardRef played = NoCard;
  // The hand slot the played card came from, -1 for the deck's top.
  std::int8_t playedFromSlot = -1;
};

// The one-battle flags of a creature (the disc's Player flags at +0x178).
struct BattleFlags {
  bool counter = false;
  bool countered = false;
  bool firstAttack = false;
  // Bit 1: its creature card's support is void; bit 2: its option card's support too.
  std::uint8_t voided = 0;
  bool crash = false;
  bool eatUp = false;
  bool tripled = false;
  bool revive = false;
};

// The registers of a player's active creature.
struct Fighter {
  std::int32_t hp = 0;
  std::int32_t hpBeforeBattle = 0;
  std::int32_t hpAfterBattle = 0;
  std::int32_t damageTaken = 0;
  std::int32_t hpGain = 0;
  std::int32_t reviveHp = 0;
  std::array<std::int32_t, AttackCount> baseAttacks{};
  std::array<std::int32_t, AttackCount> shownAttacks{};
  std::array<std::int32_t, AttackCount> attackDamage{};
  std::uint8_t specialty = 0;
  std::uint8_t statPenalty = 0;
  std::uint8_t usedAttack = 0;
  std::uint8_t attackChoice = NoAttack;
  bool hasBattled = false;
  BattleFlags flags;
};

// A stat of a creature put on the field without evolving: halved for each level over the first two,
// in tens (fighter.statPenalty is the level it was placed at).
[[nodiscard]] std::int32_t placedStat(std::int32_t value, std::uint8_t statPenalty);

struct PlayerState {
  std::array<CardId, DeckSize> deck{};
  std::array<const CardDef*, DeckSize> cards{};
  PlayerZones zones;
  Fighter fighter;
  std::uint8_t wins = 0;
  CpuStyle style;
  std::vector<CardId> partners;

  [[nodiscard]] const CardDef& card(CardRef ref) const {
    return *cards[static_cast<std::size_t>(ref)];
  }
  [[nodiscard]] CardRef active() const { return zones.stack.top(); }
  [[nodiscard]] bool handHas(CardKind kind) const;
  [[nodiscard]] bool isPartner(CardRef ref) const;
};

enum class Phase : std::uint8_t {
  Redraw,
  Place,
  ChargePoints,
  PlayEvolveCard,
  EvolveTarget,
  Evolve,
  Attack,
  DefenderSupport,
  AttackerSupport,
  Over,
};

struct DuelState {
  std::array<PlayerState, 2> players;
  DuelRules rules;
  ruleset::Random random{0};
  Phase phase = Phase::Redraw;
  std::uint8_t turnPlayer = 0;
  std::int8_t winner = -1;
  std::int32_t supportRegister = 0;
  std::uint32_t turn = 0;

  [[nodiscard]] PlayerState& player(std::size_t index) { return players[index]; }
  [[nodiscard]] const PlayerState& player(std::size_t index) const { return players[index]; }
};

} // namespace dwe::game::card_duel
