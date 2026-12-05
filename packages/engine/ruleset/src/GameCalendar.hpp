#pragma once

#include <cstdint>

namespace dwe::ruleset {

// The calendar is fixed; how long a minute lasts and how many days a year has are rules.
inline constexpr std::int64_t MinutesPerHour = 60;
inline constexpr std::int64_t HoursPerDay = 24;

// A moment of the game's calendar.
struct GameTime {
  std::int32_t year = 0;
  std::int32_t day = 0; // of the year, from 0
  std::int32_t hour = 0;
  std::int32_t minute = 0;

  friend bool operator==(const GameTime&, const GameTime&) = default;
};

// The `clock` section. The original counts time in frames of its game loop: the care rules run
// every so many frames, so the clock keeps that unit and the systems can count in it.
struct ClockRules {
  // Frames of the original's game loop per real second at normal speed.
  double framesPerSecond = 20.0;
  // Frames per game minute.
  std::int64_t framesPerMinute = 20;
  // Days per game year.
  std::int32_t daysPerYear = 30;
  // The year goes back to 0 when it reaches this.
  std::int32_t yearLimit = 100;
  // When a new game starts.
  GameTime start{.year = 0, .day = 0, .hour = 8, .minute = 0};
};

// What crossing a stretch of game time went through: how many frames, and how many minute, hour,
// day and year boundaries. A system that does something every hour loops `hours` times, so a
// fast-forward of days does the same as playing them.
struct ClockAdvance {
  std::int64_t frames = 0;
  std::int64_t minutes = 0;
  std::int64_t hours = 0;
  std::int64_t days = 0;
  std::int64_t years = 0;
};

// The game's calendar under a ruleset's clock rules: how many frames its units last, and the frames
// since year 0, day 0 at midnight of a moment and back.
class GameCalendar {
public:
  explicit GameCalendar(const ClockRules& rules) : rules_(rules) {}

  [[nodiscard]] const ClockRules& rules() const { return rules_; }

  [[nodiscard]] std::int64_t framesPerHour() const {
    return rules_.framesPerMinute * MinutesPerHour;
  }
  [[nodiscard]] std::int64_t framesPerDay() const { return framesPerHour() * HoursPerDay; }
  [[nodiscard]] std::int64_t framesPerYear() const { return framesPerDay() * rules_.daysPerYear; }

  // The frames from year 0, day 0 at midnight to that moment.
  [[nodiscard]] std::int64_t framesAt(const GameTime& time) const;

  // The moment that many frames after year 0, day 0 at midnight; the year wraps at the year limit.
  [[nodiscard]] GameTime timeAt(std::int64_t elapsed) const;

  // The boundaries crossed going from one count of frames to a later one.
  [[nodiscard]] ClockAdvance crossed(std::int64_t from, std::int64_t to) const;

private:
  ClockRules rules_;
};

} // namespace dwe::ruleset
