#pragma once

#include <Battle.hpp>
#include <BattleRequests.hpp>
#include <CoreError.hpp>
#include <Tournament.hpp>
#include <TournamentAdapterDesc.hpp>

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>

namespace dwe::session {

class GameSession;
class TournamentTables;

// The tournament being fought (utils2.c: startTournament, std_setup.c: STD_tournamentMain): the
// cup entered, its rivals and bracket, the three matches as battles, the partner's recovery between
// them and, at the end, the record, the cup's trigger and the wins the script reads.
class TournamentRun {
public:
  TournamentRun(const TournamentAdapterDesc& desc, const TournamentTables& tables)
      : desc_(desc), tables_(&tables) {}

  // Starts the cup in the cup variable on the active map's script: draws its rivals and its
  // bracket. Fails (logged by the caller) when there are no rules, cup or rivals.
  core::Result<void> begin(GameSession& session);
  // Drops the tournament being fought (the rules read again).
  void reset() { bracket_.reset(); }
  [[nodiscard]] bool running() const { return bracket_.has_value(); }
  [[nodiscard]] const game::tournament::Bracket* bracket() const {
    return bracket_ ? &*bracket_ : nullptr;
  }
  [[nodiscard]] std::int32_t cup() const { return cup_; }
  // The round being played (0 to 2) and the matches won so far.
  [[nodiscard]] std::size_t round() const { return round_; }
  [[nodiscard]] std::int32_t wins() const { return wins_; }
  // The cup entered's grade card (STD_GRADES); empty when unknown.
  [[nodiscard]] std::string cardImage() const;

  // The next match as a battle (STD_initializeOpponent, STD_combatMain): the round's rival, the
  // clock, no fleeing; `partner` and `tamer` stand where the fight starts.
  core::Result<BattleRequest> matchRequest(GameSession& session, game::battle::Point partner,
                                           game::battle::Point tamer, std::string map,
                                           game::battle::Point rival);
  // A match's end, after the battle adapter gave it to the partner: the partner gets a fifth of its
  // maximum HP and MP back (STD_deinitializeCombat). Whether another match follows.
  bool matchOver(GameSession& session, game::battle::Outcome outcome);
  // The tournament's end (startTournament): the record, the cup's trigger when it is won, the
  // registration cleared and the wins in the result variable. The wins.
  core::Result<std::int32_t> finish(GameSession& session);

private:
  TournamentAdapterDesc desc_;
  const TournamentTables* tables_;
  std::optional<game::tournament::Bracket> bracket_;
  std::int32_t cup_ = 0;
  std::size_t round_ = 0;
  std::int32_t wins_ = 0;
  bool lost_ = false;
};

} // namespace dwe::session
