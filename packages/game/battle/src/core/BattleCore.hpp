#pragma once

#include <Battle.hpp>
#include <BattleFlights.hpp>
#include <BattleGround.hpp>
#include <FixedStep.hpp>

#include <memory>
#include <optional>
#include <vector>

#include "core/battle_system.hpp"

namespace dwe::game::battle {

struct BattleContext;

// What a Battle owns, behind its facade and its controls: the rules it plays by, the state, the
// rolls and what the frames hand back. It lives on the heap, so a moved battle keeps every pointer
// a frame's context holds into it.
struct BattleCore {
  const BattleRules* rules;
  const MoveCatalog* moves;
  BattleStrategies strategies;
  ruleset::Random random;
  core::FixedStep clock;
  std::unique_ptr<BattleSystem> system;
  // Whether random is the original's generator (useOriginalRolls).
  bool originalRolls = false;
  HitParticles hitParticles;
  StatusVisuals statusVisuals;
  BattleSetup setup;
  BattleState state;
  BattleEvents events;
  std::optional<BattleResult> result;
  const BattleGround* ground = nullptr;
  const AttackFlights* flights = nullptr;
  bool chargePressed = false;
  bool cheered = false;
  std::vector<AllyResult> allyResults;
  ScalingFactors scaling;
  bool delivered = false;
};

void finishBattle(BattleCore& core, Outcome outcome, bool draw = false);
// std_main.c: STD_checkEndCondition, for a tournament match: whether it ended this frame.
bool endMatch(BattleCore& core);
// A co-op battle's end (apps/docs/architecture/coop-combat.md §4.7, §4.8): partners leave as they
// finish running off or their countdown ends; it is over when the enemies are down with a
// partner standing, or no partner is left. Whether it ended this frame.
bool endCoop(BattleCore& core);
// Whether a battle without flee that no fighter can act in ended by HP this frame.
bool endStalemate(BattleCore& core, const BattleContext& context);
// Scales the enemies for the partners that have not run off, keeping the fraction of HP and MP
// each has (apps/docs/architecture/coop-difficulty.md §4); their original stats stay in
// startStats, which the rewards read.
void scaleEnemies(BattleCore& core);
// An enemy fighter made from `combatant` as a battle starts it (with the difficulty's stats).
core::Result<Fighter> enemyFighterOf(const Combatant& combatant, const BattleRules& rules,
                                     const MoveCatalog& moves, bool scripted);
// The frame's context, with its events going to `events`.
BattleContext contextOf(BattleCore& core, BattleEvents& events);
[[nodiscard]] core::Result<void> commandable(const BattleCore& core, FighterId side);
// A duel's side gives up: the other side wins at once (nothing outside a duel or once it ended).
void concedeMatch(BattleCore& core, FighterId side);
// The events not yet returned by step(): those of the last frame are dropped once returned.
BattleEvents& pendingEvents(BattleCore& core);

} // namespace dwe::game::battle
