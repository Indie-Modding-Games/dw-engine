#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <utility>
#include <vector>

// The data of the card duel as the base pack's duel/ folder holds it (cards.yaml, decks.yaml,
// ai.yaml), read from the player's own disc. Names and texts are not here: the rules never read
// them. apps/docs/modules/game/card_duel.md lists every field and its source.
namespace dwe::game::card_duel {

using CardId = std::uint16_t;

inline constexpr std::size_t DeckSize = 30;
inline constexpr std::size_t AttackCount = 3;
inline constexpr std::size_t SpecialtyCount = 5;
inline constexpr std::size_t MaxConditions = 2;
inline constexpr std::size_t MaxActions = 3;
inline constexpr std::size_t ConditionOperands = 6;
inline constexpr std::size_t ConditionOps = 4;
inline constexpr std::size_t ActionOperands = 3;
inline constexpr std::size_t ActionOps = 2;

enum class CardKind : std::uint8_t { Creature, Option, Evolve };

// A creature card's level: a card evolves into one of the next level (Armor is a side step).
enum class Level : std::uint8_t { First, Armor, Second, Third };
inline constexpr std::uint8_t LevelCount = 4;

// What an evolve card does.
enum class EvolveEffect : std::uint8_t {
  PlusPoints,
  SkipLevel,
  Free,
  SameLevel,
  Devolve,
  Always,
  ArmorUp,
  ArmorDown,
};
inline constexpr std::uint8_t EvolveEffectCount = 8;

// One value of an effect: where it comes from (EffectSource in CardDuelEffects.hpp) and the
// constant that source 0 returns.
struct EffectOperand {
  std::uint8_t source = 0;
  std::int16_t value = 0;
};

// (v0 op0 v1 op1 v2) compare (v3 op2 v4 op3 v5): the effect runs only when every condition holds.
struct EffectCondition {
  std::array<EffectOperand, ConditionOperands> operands{};
  std::array<std::uint8_t, ConditionOps> ops{};
  std::uint8_t compare = 0;
};

// An action of kind `kind` with the value (v2 op1 v1) op0 v0.
struct EffectAction {
  std::uint8_t kind = 0;
  std::array<EffectOperand, ActionOperands> operands{};
  std::array<std::uint8_t, ActionOps> ops{};
};

// A card's support effect: its priority (0 never runs, then 3 first, 2, 1), the conditions and
// the actions in order.
struct EffectScript {
  std::uint8_t priority = 0;
  std::vector<EffectCondition> conditions;
  std::vector<EffectAction> actions;
};

struct CreatureStats {
  std::uint8_t specialty = 0;
  Level level = Level::First;
  std::int16_t evolveCost = 0;
  std::int16_t pointValue = 0;
  std::int16_t hp = 0;
  std::array<std::int16_t, AttackCount> attacks{};
  std::uint8_t crossEffect = 0;
};

struct CardDef {
  CardId id = 0;
  CardKind kind = CardKind::Creature;
  // 0: never a prize; else the prize roll's rank.
  std::uint8_t rewardRank = 0;
  // Creature cards only.
  CreatureStats creature;
  // Creature and option cards.
  EffectScript support;
  // Evolve cards only.
  EvolveEffect evolve = EvolveEffect::PlusPoints;
};

// The four styles of a computer duellist, 0 to 3 each: how it places, attacks, redraws and plays
// support cards.
struct CpuStyle {
  std::uint8_t place = 0;
  std::uint8_t attack = 0;
  std::uint8_t redraw = 0;
  std::uint8_t support = 0;
};

struct DeckDef {
  std::uint16_t id = 0;
  std::array<CardId, DeckSize> cards{};
  CpuStyle style;
  std::uint8_t stage = 0;
  std::uint8_t stageArg = 0;
  std::uint8_t prizePack = 0;
  std::uint8_t partnerArmor = 0;
};

// The cards the computer looks for by id when it picks a support card.
struct AiCardLists {
  std::vector<CardId> voiding;
  std::vector<CardId> pileEffect;
  std::vector<CardId> revive;
  std::vector<CardId> recovery;
  // Pile-effect cards the computer only plays with at least this many cards in its discard pile.
  std::vector<std::pair<CardId, std::int32_t>> pileEffectMinDiscard;
};

// Every card, deck and list of a pack's duel/ folder.
class CardDuelData {
public:
  CardDuelData() = default;
  CardDuelData(std::vector<CardDef> cards, std::vector<DeckDef> decks, AiCardLists ai);

  [[nodiscard]] const CardDef* card(CardId id) const;
  [[nodiscard]] const DeckDef* deck(std::uint16_t id) const;
  [[nodiscard]] std::span<const CardDef> cards() const { return cards_; }
  [[nodiscard]] std::span<const DeckDef> decks() const { return decks_; }
  [[nodiscard]] const AiCardLists& ai() const { return ai_; }

private:
  std::vector<CardDef> cards_;
  std::vector<DeckDef> decks_;
  AiCardLists ai_;
  std::vector<std::int32_t> cardIndex_;
};

} // namespace dwe::game::card_duel
