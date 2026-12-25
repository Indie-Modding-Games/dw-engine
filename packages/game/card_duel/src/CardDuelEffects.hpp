#pragma once

#include <CardDuel.hpp>
#include <CardDuelEvents.hpp>
#include <CardDuelState.hpp>

#include <cstdint>

// The support cards' effect language and the battle (apps/docs/modules/game/card_duel.md).
namespace dwe::game::card_duel {

// Where an operand's value comes from. "Own" is the card's player, "foe" the other one.
enum class EffectSource : std::uint8_t {
  Constant,
  OwnSpecialty,
  FoeSpecialty,
  OwnHp,
  FoeHp,
  OwnCircle,
  FoeCircle,
  OwnTriangle,
  FoeTriangle,
  OwnCross,
  FoeCross,
  OwnAttackEach,
  FoeAttackEach,
  OwnLevel,
  FoeLevel,
  OwnEvolveDepth,
  FoeEvolveDepth,
  OwnUsedAttack,
  FoeUsedAttack,
  FoeSupportKind,
  IsDefender,
  OwnHandCount,
  FoeHandCount,
  OwnPointCards,
  FoePointCards,
  OwnDiscardEmpty,
  Register,
  OwnDeckCount,
  FoeDeckCount,
};

enum class EffectOp : std::uint8_t { Add, Subtract, Multiply, Divide };
enum class EffectCompare : std::uint8_t {
  Less,
  LessEqual,
  Greater,
  GreaterEqual,
  NotEqual,
  Equal,
  // Left empty on the disc, where it never holds; here it asks for the same value.
  Unset = 255,
};

enum class ActionKind : std::uint8_t {
  SetOwnSpecialty = 0,
  SetFoeSpecialty = 1,
  SetOwnHp = 2,
  SetFoeHp = 3,
  SetOwnCircle = 4,
  SetFoeCircle = 5,
  SetOwnTriangle = 6,
  SetFoeTriangle = 7,
  SetOwnCross = 8,
  SetFoeCross = 9,
  SetOwnAttacks = 10,
  SetFoeAttacks = 11,
  ForceOwnAttack = 16,
  ForceFoeAttack = 17,
  SetRegister = 25,
  DiscardOwnHand = 26,
  DiscardFoeHand = 27,
  DiscardOwnSupportCards = 28,
  DiscardFoeSupportCards = 29,
  ReturnOwnHand = 30,
  ReturnFoeHand = 31,
  MillOwnDeck = 32,
  MillFoeDeck = 33,
  RecoverOwnDiscard = 34,
  RecoverFoeDiscard = 35,
  DiscardOwnPoints = 36,
  DiscardFoePoints = 37,
  ShuffleOwnDeck = 42,
  ShuffleFoeDeck = 43,
  VoidFoeCreatureSupport = 44,
  VoidFoeSupport = 45,
  DrawPartner = 46,
  ShiftFoeAttack = 47,
  Revive = 48,
  DrawOwn = 49,
  DrawFoe = 50,
  EatUp = 51,
  Counter = 52,
  FirstAttack = 53,
};

enum class CrossEffect : std::uint8_t {
  None,
  FirstAttack,
  ZeroCircle,
  ZeroTriangle,
  ZeroCross,
  CounterCircle,
  CounterTriangle,
  CounterCross,
  Crash,
  EatUp,
  VoidSupport,
  TripleVsSpecialty0,
  TripleVsSpecialty1,
  TripleVsSpecialty2,
  TripleVsSpecialty3,
  TripleVsSpecialty4,
};

// One run of effects: a played duel moves cards and tells events; a quiet run (the computer's
// look-ahead) only changes the battle registers, as the disc's quiet mode does.
struct EffectRun {
  DuelState& state;
  DuelEvents* events = nullptr;
  bool quiet = false;
};

inline constexpr std::int32_t NoOperand = -1;

std::int32_t calcSupportValue(std::int32_t a, std::uint8_t op, std::int32_t b, std::int32_t cap);
bool compareSupportValues(std::int32_t a, std::uint8_t compare, std::int32_t b);
std::int32_t supportOperand(const DuelState& state, std::uint8_t self, EffectOperand operand,
                            std::size_t slot);

// Runs a support effect for player `self`; false when a condition does not hold.
bool runSupportEffect(EffectRun run, std::uint8_t self, const EffectScript& script);
void applySupportAction(EffectRun run, std::uint8_t self, std::uint8_t kind, std::int32_t value,
                        std::size_t slot);
void applyCrossEffect(EffectRun run, std::uint8_t self, std::uint8_t crossEffect);

// The battle of the played supports and the chosen attacks: fills each fighter's hpAfterBattle
// and leaves hp as it was before the strikes.
void resolveBattle(EffectRun run);

// The battle that `move` sets off, stopped before its strikes land: the supports played and run,
// the attacks as they changed them and each fighter's hpAfterBattle. `before` is the duel right
// before that move.
[[nodiscard]] DuelState battleScene(DuelState before, const Move& move);

} // namespace dwe::game::card_duel
