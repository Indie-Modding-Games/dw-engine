#pragma once

#include <CoreError.hpp>
#include <Tournament.hpp>
#include <TournamentAdapterDesc.hpp>

#include <cstddef>
#include <cstdint>
#include <map>
#include <optional>
#include <string>

namespace dwe::session {

class GameSession;
class TournamentTables;

// The cup the partner is entered in and its day of the year, from 0.
struct CupEntry {
  std::int32_t cup = 0;
  std::int32_t day = 0;

  friend bool operator==(const CupEntry&, const CupEntry&) = default;
};

// The registration at the counter (story routine 18: dget/dget.c: initTournamentSchedule) and its
// reminder each frame (tournament.c: updateTournamentRegistration).
class TournamentRegistration {
public:
  TournamentRegistration(const TournamentAdapterDesc& desc, const TournamentTables& tables)
      : desc_(desc), tables_(&tables) {}

  // Whether the partner is registered already (trigger 37): the routine then ends at once.
  [[nodiscard]] bool registered() const;
  [[nodiscard]] std::optional<CupEntry> entry(std::int32_t daysPerYear) const;
  // The five days' schedule from today on the active map's script (fillEnabledTournamentTable),
  // with what the partner may enter; clears the cup variable (writePStat(3, 0xFF)).
  core::Result<game::tournament::Schedule> openSchedule(GameSession& session);
  // The key of a cup's text in the active map's script (the show_textbox of its entry 0,
  // initTournamentInfo) as the schedule opened last read it; empty when unknown.
  [[nodiscard]] std::string cupTextKey(std::int32_t cup) const;
  // The cup picked (tickTournamentSchedule: writePStat(3, cup)).
  core::Result<void> chooseCup(std::int32_t cup);
  // The partner too strong for the cup picked (initTournamentSchedule state 3): trigger 40 set or
  // cleared.
  core::Result<void> markOverlevel(bool overlevel);
  // The entry (state 5): the registration's triggers, the day (the column picked: 0 today) and the
  // partner's species.
  core::Result<void> enter(GameSession& session, std::size_t column);
  // The entry's reminder, the missed cup or another partner (updateTournamentRegistration), while
  // no tournament is fought.
  void remind(GameSession& session);

private:
  TournamentAdapterDesc desc_;
  const TournamentTables* tables_;
  // The cups' text keys of the schedule opened last, by cup.
  std::map<std::int32_t, std::string> cupTexts_;
};

} // namespace dwe::session
