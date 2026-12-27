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

// What the player knows of a cup. Unknown: none of its rivals met yet, open or not, and the partner
// not entered in it; only its days are told, so no screen can give it away. The classes (D to S)
// are never unknown.
enum class CupState : std::uint8_t { Unknown, Closed, Open, Won };

// One cup of the cycle, away from the counters.
struct OutlookCup {
  std::string name;
  std::int32_t index = -1;
  std::string grade;
  bool added = false;
  std::string banner;
  // The days of the cycle it is held, from 0.
  std::vector<std::int32_t> days;
  CupState state = CupState::Unknown;
  // Whether the partner's species is among those it takes, open or not.
  bool admitsPartner = false;
  // What a closed cup still asks for.
  game::tournament::CupProgress progress;

  friend bool operator==(const OutlookCup&, const OutlookCup&) = default;
};

// The cups of the whole cycle as the counters would answer now: open by the story's progress and
// with the partner's species among those they take. The cups' lists are read once, from the
// scripts the ruleset names (schedule.counters); without them a base cup counts as closed.
class TournamentOutlook {
public:
  TournamentOutlook(const TournamentAdapterDesc& desc, const TournamentTables& tables)
      : desc_(desc), tables_(&tables) {}

  [[nodiscard]] std::vector<OutlookDay> days(GameSession& session);
  // Every cup held on some day of the cycle, in the table's order. Before the city has its arena,
  // only the known ones with a counter of their own.
  [[nodiscard]] std::vector<OutlookCup> cups(GameSession& session);
  [[nodiscard]] bool arenaOpen() const;
  // Whether the cup was ever won: its story trigger, or by id in the collections' record.
  [[nodiscard]] bool won(const game::collections::CupDefinition& cup) const;

private:
  struct CounterCup {
    std::optional<game::tournament::CupData> data;
    std::vector<std::int32_t> localList;
  };
  void readCounter(const game::tournament::ScheduleRules& schedule);
  // Whether the rules, the story and the species it asks are there; reads the counters.
  [[nodiscard]] bool ready();
  [[nodiscard]] bool admits(const game::collections::CupDefinition& cup, GameSession& session);
  // None for a base cup whose lists are not known.
  [[nodiscard]] std::optional<game::tournament::CupProgress>
  progressOf(const game::collections::CupDefinition& cup) const;
  [[nodiscard]] std::vector<std::int32_t>
  daysHeld(const game::collections::CupDefinition& cup) const;
  [[nodiscard]] bool entered(const game::collections::CupDefinition& cup) const;

  TournamentAdapterDesc desc_;
  const TournamentTables* tables_;
  std::map<std::int32_t, CounterCup> cups_;
  bool read_ = false;
};

} // namespace dwe::session
