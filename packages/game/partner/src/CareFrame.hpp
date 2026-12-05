#pragma once

#include <GameCalendar.hpp>

#include <cstdint>

// One frame of the game clock as the care rules see it: each rule runs on the frame of the day the
// original checks (partner_impl.c: tickConditions).
namespace dwe::game::partner {

struct FrameTime {
  std::int64_t frameOfDay = 0;
  std::int64_t day = 0;
  std::int32_t hour = 0;
  std::int32_t minute = 0;
};

[[nodiscard]] inline std::int64_t framesPerHour(const ruleset::ClockRules& clock) {
  return clock.framesPerMinute * ruleset::MinutesPerHour;
}

[[nodiscard]] inline FrameTime frameAt(std::int64_t elapsedFrame,
                                       const ruleset::ClockRules& clock) {
  const std::int64_t perHour = framesPerHour(clock);
  const std::int64_t perDay = perHour * ruleset::HoursPerDay;
  const std::int64_t ofDay = elapsedFrame % perDay;
  return {.frameOfDay = ofDay,
          .day = elapsedFrame / perDay,
          .hour = static_cast<std::int32_t>(ofDay / perHour),
          .minute = static_cast<std::int32_t>((ofDay % perHour) / clock.framesPerMinute)};
}

[[nodiscard]] inline bool every(const FrameTime& time, std::int64_t frames) {
  return frames > 0 && time.frameOfDay % frames == 0;
}

[[nodiscard]] inline bool everyMinutes(const FrameTime& time, std::int64_t minutes,
                                       const ruleset::ClockRules& clock) {
  return every(time, minutes * clock.framesPerMinute);
}

[[nodiscard]] inline bool hourly(const FrameTime& time, const ruleset::ClockRules& clock) {
  return every(time, framesPerHour(clock));
}

} // namespace dwe::game::partner
