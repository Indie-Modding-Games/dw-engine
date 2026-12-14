#pragma once

#include <BattleMoves.hpp>
#include <BattleState.hpp>

#include <cstdint>
#include <optional>
#include <vector>

namespace dwe::game::battle {

// What happened in a frame, for the UI to play animations, numbers and sounds. Each event names the
// fighters by id and, where there is one, the move by its catalog reference; the UI keys its
// animations on the kind and the move id.
enum class EventKind : std::uint8_t {
  CommandGiven,    // `command` reached the partner
  TargetChanged,   // `fighter` now aims at `other`
  Disobeyed,       // `fighter` ignores orders for a while
  MoveQueued,      // `fighter` plans `move`
  AttackStarted,   // `fighter` starts `move` against `other` (none: at the air or itself)
  AttackReleased,  // the attack of `fighter` leaves it (the projectile, the swing that lands)
  AttackLanded,    // `move` of `other` touched `fighter`; it hits or is blocked on the next frame
  AttackHit,       // `move` of `other` hit `fighter` for `amount`
  AttackBlocked,   // `fighter` blocked `move` of `other`, taking `amount`
  AttackMissed,    // the attack of `other` reached nothing it could hurt
  Countered,       // `fighter` counters `other`
  Buffed,          // `move` raised the stats of `fighter`
  OffenseRaised,   // a support move raised the offense of `fighter` by `amount`
  DefenseRaised,   // a support move raised the defense of `fighter` by `amount`
  SpeedRaised,     // a support move raised the speed of `fighter` by `amount`
  StatusApplied,   // `status` on `fighter`
  StatusCleared,   // `status` off `fighter`
  PoisonDamage,    // poison took `amount` from `fighter`
  FinisherReady,   // the gauge of `fighter` is full
  FinisherStarted, // `fighter` starts the aura of `move`
  FinisherCharged, // the partner's charge is now `amount`
  Fainted,         // `fighter` fell
  Revived,         // `fighter` got up with `amount` HP
  FleeStarted,     // the tamer calls the partner back
  ItemThrown,      // the tamer throws an item at the partner
  ItemLanded,      // the thrown item reached the partner and did its effect
  HpRestored,      // a thrown item healed `amount` HP of `fighter` (as the item reads, not capped)
  MpRestored,      // a thrown item healed `amount` MP of `fighter` (as the item reads, not capped)
  HealingShown,    // a thrown item's healing particles rise over `fighter`; `amount` 1 with a ring
  BattleEnded,     // the result is ready
  PartnerLeft,     // co-op: `fighter` left the battle, which goes on (its departure says how)
  // The Folder battle (folder/state.hpp). An order's events carry its technique in `move`, its
  // target in `other` and its number in `amount`, unless they say otherwise.
  OrderReceived,     // the order joined the queue of `fighter`
  OrderReplaced,     // a newer order took the queue place of this one
  OrderPhaseChanged, // the active order of `fighter` is in phase `amount` (OrderPhase)
  OrderDone,         // the active order finished its recovery
  OrderInterrupted,  // a hit or a status cut the order; it waits again at the queue's front
  OrderInvalid,      // the order cannot go on: `amount` is the OrderProblem
  OrderCancelled,    // the order stopped being valid or the trainer dropped it: `amount` is the
                     // OrderProblem
  StanceChanged,     // `fighter` moves by stance `amount` (Stance)
  DefenseBroken,   // the defense bar of `fighter` filled: its defense is broken for `amount` frames
  DefenseRestored, // the break of `fighter` ended
  CriticalHit,     // `move` of `other` hits `fighter` critically (a ruleset's battle_extras)
  WildEvolutionStarted, // the wild `fighter` begins to evolve: the fight freezes `amount` frames
  WildEvolved,          // the wild `fighter` is now its new species (its combatant's)
};

struct BattleEvent {
  EventKind kind = EventKind::BattleEnded;
  FighterId fighter = PartnerId;
  std::optional<FighterId> other;
  std::optional<MoveRef> move;
  std::int32_t amount = 0;
  StatusEffect status = StatusEffect::None;
  Command command = Command::None;
};

using BattleEvents = std::vector<BattleEvent>;

} // namespace dwe::game::battle
