#include <GameCalendar.hpp>

namespace dwe::ruleset {

std::int64_t GameCalendar::framesAt(const GameTime& time) const {
  return (time.year * framesPerYear()) + (time.day * framesPerDay()) +
         (time.hour * framesPerHour()) + (time.minute * rules_.framesPerMinute);
}

GameTime GameCalendar::timeAt(std::int64_t elapsed) const {
  const std::int64_t ofDay = elapsed % framesPerDay();
  const std::int64_t days = elapsed / framesPerDay();
  return {.year = static_cast<std::int32_t>((days / rules_.daysPerYear) % rules_.yearLimit),
          .day = static_cast<std::int32_t>(days % rules_.daysPerYear),
          .hour = static_cast<std::int32_t>(ofDay / framesPerHour()),
          .minute = static_cast<std::int32_t>((ofDay % framesPerHour()) / rules_.framesPerMinute)};
}

ClockAdvance GameCalendar::crossed(std::int64_t from, std::int64_t to) const {
  const auto boundaries = [&](std::int64_t length) { return (to / length) - (from / length); };
  return {.frames = to - from,
          .minutes = boundaries(rules_.framesPerMinute),
          .hours = boundaries(framesPerHour()),
          .days = boundaries(framesPerDay()),
          .years = boundaries(framesPerYear())};
}

} // namespace dwe::ruleset
