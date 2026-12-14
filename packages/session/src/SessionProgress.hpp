#pragma once

#include <SessionRecords.hpp>

#include <cstdint>
#include <optional>
#include <string>
#include <utility>

namespace dwe::session {

struct SessionParts;

// The player's progress in the playthrough: the tamer's level and record, the names given, the
// play time and whether the game was finished.
class SessionProgress {
public:
  explicit SessionProgress(SessionParts& parts);

  [[nodiscard]] const TamerState& tamer() const;
  // A tamer level change with its chance (tamer.c: addTamerLevel), kept within the tamer section's
  // limits.
  void addTamerLevel(std::int32_t chancePercent, std::int32_t amount);
  // The change addTamerLevel made that the field has not announced yet (tamer.c:
  // TAMER_LEVEL_AWARD_PENDING): only one that left the level within the limits before they were
  // applied. Not saved, as in the original.
  [[nodiscard]] const std::optional<TamerLevelChange>& tamerLevelAward() const { return award_; }
  void clearTamerLevelAward() { award_.reset(); }
  // A story order sets the tamer level (script_interp.c: scriptInstruction28to3F), kept within the
  // tamer section's limits.
  void setTamerLevel(std::int32_t level);
  // A story order changes the tamer's record (script_interp.c: scriptInstruction28to3F).
  void setTamerRecord(const TamerRecord& record);
  // The look page and a New Game+ change the tamer's look.
  void setTamerLook(TamerLook look);
  // A level change kept within the limits, without an announcement.
  void changeTamerLevel(std::int32_t change);

  // The tamer's and the partner's names; a script renames them (call_routine 32).
  [[nodiscard]] const PlayerNames& names() const { return run_.names; }
  void setNames(PlayerNames names) { run_.names = std::move(names); }

  // Counts play time, once per tick of the whole game while a game is played and not paused: the
  // field, the menus, the battles and the scenes alike (clock.c: tickPlaytime, the object addClock
  // adds next to the game clock). It stops at 999:59 (PLAYTIME_HOURS 999, minutes held at 59).
  void countPlayTime(double realSeconds);
  // The play time counted, as the save's header and the player page show it.
  [[nodiscard]] double playSeconds() const { return run_.playSeconds; }
  // A new or loaded playthrough's names and play time; no level change waits.
  void restart(PlayerNames names, double playSeconds);

  // Whether the game was finished (the original's MAIN_STATE 2): the ending's save marks it and a
  // save made then keeps it, so loading it plays the after-ending movie (main.c: main) before the
  // field.
  [[nodiscard]] bool gameCleared() const;
  // gameClearSave: the game is finished, and saves continue on `continueMap` (the File City screen
  // of getFileCityTopMap) at the player's position, or on the current map without one.
  void markGameCleared(std::optional<std::string> continueMap);
  // The save machine and the sleep's save play on as a story game (openSaveMachine and
  // partnerTickSleep set MAIN_STATE 1).
  void resumeStory();

private:
  SessionParts* parts_;
  std::optional<TamerLevelChange> award_;
  struct Run {
    PlayerNames names;
    double playSeconds = 0.0;
  } run_;
};

} // namespace dwe::session
