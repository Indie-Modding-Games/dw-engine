#pragma once

#include <CoreError.hpp>
#include <GameCalendar.hpp>
#include <Ruleset.hpp>

#include <cstdint>
#include <string_view>

namespace dwe::ruleset {

// The section of the game clock.
inline constexpr std::string_view ClockSection = "clock";

// Reads the clock section; errors name the file, line and column.
core::Result<ClockRules> readClockRules(const Section& section);

// Reads the clock section of a ruleset, which must have one.
core::Result<ClockRules> readClockRules(const Ruleset& ruleset);

// How fast real time moves the clock: the speed multiplier, and the fraction of a frame that real
// time has run past the last whole frame.
struct ClockPace {
  double speed = 1.0;
  double pendingFrames = 0.0;

  // The whole frames that real seconds make at this speed; the fraction left carries over.
  std::int64_t takeFrames(double realSeconds, double framesPerSecond);
};

// The game clock: the game time of the original, driven by real time, with a speed multiplier that
// tests, the autotest, simulations and the debug panel set at runtime. The partner, battle and
// field read it; whoever owns the game loop advances it.
class GameClock {
public:
  explicit GameClock(const ClockRules& rules);

  [[nodiscard]] const ClockRules& rules() const { return calendar_.rules(); }

  // New rules after a ruleset change; the time of day stays.
  void setRules(const ClockRules& rules);

  [[nodiscard]] GameTime time() const;

  // Frames since midnight, the original's frame counter (clock.c: CURRENT_FRAME): rules that run
  // "every 200 frames" run when this is a multiple of 200.
  [[nodiscard]] std::int64_t frameOfDay() const;

  // Frames since year 0, day 0 at midnight.
  [[nodiscard]] std::int64_t elapsedFrames() const { return elapsed_; }

  // The fraction of a frame that real time has run past the last whole frame; advance carries it
  // over.
  [[nodiscard]] double pendingFrames() const { return pace_.pendingFrames; }

  // Puts the clock back at a saved moment (elapsedFrames and pendingFrames), as loading a game
  // does. Negative values are taken as 0.
  void restore(std::int64_t elapsedFrames, double pendingFrames);

  // The fast-forward multiplier: 1 is the original's speed (a game minute per real second), 0 stops
  // the clock, 60 runs a game hour per real second. Negative values are taken as 0.
  void setSpeed(double multiplier);
  [[nodiscard]] double speed() const { return pace_.speed; }

  // Whether game time runs; the original stops it outside the field, in menus and while fishing
  // (clock.c: stopGameTime, startGameTime). Who stops it is the caller's business.
  void setRunning(bool running) { running_ = running; }
  [[nodiscard]] bool running() const { return running_; }

  // Advances by real seconds at the current speed, while running. Fractions of a frame carry over.
  ClockAdvance advance(double realSeconds);

  // Advances by whole frames, whatever the speed, while running.
  ClockAdvance advanceFrames(std::int64_t frames);

  // Jumps to an hour and minute, on the next day if it is earlier than now, as sleeping does
  // (clock.c: advanceToTime). Only the day and year boundaries count: the original does not run the
  // hourly rules for the jumped time, the sleep rules account for it.
  ClockAdvance jumpTo(std::int32_t hour, std::int32_t minute);

private:
  ClockAdvance moveTo(std::int64_t elapsed);

  GameCalendar calendar_;
  std::int64_t elapsed_ = 0;
  ClockPace pace_;
  bool running_ = true;
};

// Whole minutes since year 0, day 0 at midnight.
[[nodiscard]] inline std::int64_t elapsedMinutes(const GameClock& clock) {
  return clock.elapsedFrames() / clock.rules().framesPerMinute;
}

} // namespace dwe::ruleset
