#pragma once

#include <CollectionsCup.hpp>
#include <Tournament.hpp>
#include <TournamentAdapterDesc.hpp>

#include <cstdint>
#include <map>
#include <optional>
#include <string>
#include <vector>

namespace dwe::session {

class GameSession;
class TournamentTables;

// One day of the schedule's cycle, away from the counters: the cup to name (one the player may
// enter before any other, then the one held on the fewest days) and whether he may enter it. No
// name on a day without cups.
struct OutlookDay {
  // Its table name and number; `added` for a pack's cup, whose name is a text of its own.
  std::string name;
  std::int32_t index = -1;
  bool added = false;
  bool enterable = false;

  friend bool operator==(const OutlookDay&, const OutlookDay&) = default;
};

// The cups of the whole cycle as the counters would answer now: open by the story's progress and
// with the partner's species among those they take. The cups' lists are read once, from the
// scripts the ruleset names (schedule.counters); without them a base cup counts as closed.
class TournamentOutlook {
public:
  TournamentOutlook(const TournamentAdapterDesc& desc, const TournamentTables& tables)
      : desc_(desc), tables_(&tables) {}

  [[nodiscard]] std::vector<OutlookDay> days(GameSession& session);

private:
  struct CounterCup {
    std::optional<game::tournament::CupData> data;
    std::vector<std::int32_t> localList;
  };
  void readCounter(const game::tournament::ScheduleRules& schedule);
  [[nodiscard]] bool enterable(const game::collections::CupDefinition& cup, GameSession& session);

  TournamentAdapterDesc desc_;
  const TournamentTables* tables_;
  std::map<std::int32_t, CounterCup> cups_;
  bool read_ = false;
};

} // namespace dwe::session
