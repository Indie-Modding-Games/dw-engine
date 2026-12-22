#pragma once

#include <CardDuelState.hpp>

#include <cstdint>
#include <vector>

// What a move made happen, in order, for the screen to play back. `card` is a deck position of
// `player` (NoCard when none) and `value` depends on the kind.
namespace dwe::game::card_duel {

enum class EventKind : std::uint8_t {
  TurnStarted,
  Drew,
  Redrew, // value 1 when forced (no creature anywhere)
  Placed, // value: the stat penalty
  PointsCharged,
  PointsDiscarded,
  EvolveCardPlayed,
  EvolveCardDiscarded,
  EvolveCardReturned,
  Evolved, // value: the evolve effect, or -1 for a plain evolve
  Devolved,
  CardDiscarded,
  CardToHand,
  CardToDeck,
  Shuffled,
  AttackChosen, // value: 0 circle, 1 triangle, 2 cross
  SupportPlayed,
  SupportRan,    // value 0: it ran, 1: a condition failed, 2: voided, 3: an evolve card
  ActionApplied, // value: the action kind
  ActionFailed,  // value: the action kind
  CrossEffect,   // value: the cross effect
  Strike,        // value: the damage
  HpSet,         // value: the new HP
  Knockout,
  Revived, // value: the HP it comes back with
  TurnEnded,
  DuelOver, // player: the winner; value 0: wins, 1: the loser has no creature left
};

enum class DuelEndReason : std::uint8_t { Wins, NoCreatures };

struct DuelEvent {
  EventKind kind = EventKind::TurnStarted;
  std::uint8_t player = 0;
  CardRef card = NoCard;
  std::int32_t value = 0;

  bool operator==(const DuelEvent&) const = default;
};

using DuelEvents = std::vector<DuelEvent>;

} // namespace dwe::game::card_duel
