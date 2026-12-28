#pragma once

#include <CoreError.hpp>
#include <GameClock.hpp>

#include <cstdint>
#include <string_view>

namespace dwe::session {

class GameSession;

// A jump of the calendar the console asks for (docs/modules/apps/game.md, «Developer
// tools»): the moment to go to, in minutes since the first day's midnight, and whether the partner
// lives the hours in between.
struct DateJump {
  std::int64_t minute = 0;
  bool ages = false;
};

// The jump a line asks for from the clock's time: "days <n>", "hours <n>" (both may be negative),
// "hour <0-23>" of the same day, or "to <year> <day>", counted from 1 as the menu shows them, at
// the same time of day. A last word "ages" makes the partner live it.
[[nodiscard]] core::Result<DateJump> readDateJump(std::string_view text,
                                                  const ruleset::GameClock& clock);

// Whether this game may move its own clock: never while it shares one with other players.
[[nodiscard]] bool canJumpToDate(const GameSession& session);

// Goes to the jump's moment. The world's new days start as at midnight, one each (a jump back to
// another day starts one), so the shops, the pickups, the cups and the sky follow the new date.
core::Result<void> jumpToDate(GameSession& session, const DateJump& jump);

} // namespace dwe::session
