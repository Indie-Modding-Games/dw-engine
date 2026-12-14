#pragma once

#include <BattleCombatant.hpp>
#include <BattleRequests.hpp>
#include <CoreError.hpp>

#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace dwe::game::versus {
struct VersusFighter;
} // namespace dwe::game::versus

namespace dwe::session {

class BattleMoveBook;
class BattleTables;
class GameSession;

// The fighters a battle starts with: the partner, a visiting partner and a versus record's.
class BattleFighters {
public:
  BattleFighters(const BattleTables& tables, const BattleMoveBook& book)
      : tables_(&tables), book_(&book) {}

  // The partner as a fighter: its species' row, stats, HP, MP and equipped moves.
  [[nodiscard]] core::Result<game::battle::Combatant>
  partnerCombatant(const GameSession& session) const;
  // This session's partner as a visitor to another game's world (the co-op guest's, for the host
  // to build its fighter from).
  [[nodiscard]] VisitingPartner visitorOf(const GameSession& session) const;
  // A visiting partner as a fighter: its species' row, its stats, HP, MP and equipped moves.
  [[nodiscard]] core::Result<game::battle::Combatant>
  visitingCombatant(const VisitingPartner& partner) const;
  // A registered partner as a versus fighter (vs_scene.c: VS_loadFighterEntities): its species'
  // row, its record's stats at full HP and MP, its three techniques and its species' finisher
  // (VS_getFirstSpecialMove), with the normal charge mode, and its boosted technique when
  // `boosted` and it equips it. Fails on a species or a move this content does not have.
  [[nodiscard]] core::Result<game::battle::Combatant>
  versusCombatant(const game::versus::VersusFighter& fighter, bool boosted) const;
  // The boosted techniques (the option boosted_techniques; apps/docs/modules/game/battle.md,
  // «Boosted techniques»): with them on, a partner that knows its species' boosted technique fights
  // with the catalog's boosted copy of it. Off until the game turns them on.
  void setBoostedMoves(bool on) { boostedOn_ = on; }
  [[nodiscard]] bool boostedMoves() const { return boostedOn_; }
  // The wild evolution (the option wild_evolution): with it on, a ruleset's battle_extras
  // wild_evolution may make a wild enemy evolve mid-fight. Off until the game turns it on.
  void setWildEvolution(bool on) { wildEvolutionOn_ = on; }
  [[nodiscard]] bool wildEvolution() const { return wildEvolutionOn_; }
  // The stance the partner starts a Folder battle in (the option battle_start_stance).
  void setStartStance(game::battle::Stance stance) { startStance_ = stance; }
  // The battle bits option (battle_bits): a won battle's bits are multiplied by it; 1 until the
  // game sets it.
  void setBitsMultiplier(std::int32_t multiplier) { bitsMultiplier_ = multiplier; }
  [[nodiscard]] std::int32_t bitsMultiplier() const { return bitsMultiplier_; }

private:
  void boost(game::battle::Combatant& fighter, std::string_view species,
             std::vector<std::string> known) const;

  const BattleTables* tables_;
  const BattleMoveBook* book_;
  bool boostedOn_ = false;
  bool wildEvolutionOn_ = false;
  game::battle::Stance startStance_ = game::battle::Stance::Aggressive;
  std::int32_t bitsMultiplier_ = 1;
};

} // namespace dwe::session
