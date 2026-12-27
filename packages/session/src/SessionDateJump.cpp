#include <CoreMessage.hpp>
#include <CoreNumberText.hpp>
#include <GameSession.hpp>
#include <SessionCare.hpp>
#include <SessionDateJump.hpp>
#include <SessionWorldClock.hpp>

#include <array>
#include <cstddef>
#include <optional>
#include <string>

namespace dwe::session {
namespace {

constexpr std::string_view BadJump =
    "'{}' is not a date jump: days <n>, hours <n>, hour <0-23> or to <year> <day>";
constexpr std::string_view NoSuchDate = "'{}' is before the first day or past year {}";
constexpr std::string_view SharedClock = "the clock is shared with other players";
constexpr std::string_view NotBackwards = "the partner cannot live a jump back";

constexpr std::int64_t MinutesPerDay = ruleset::HoursPerDay * ruleset::MinutesPerHour;
// The most years the save's screens have room for.
constexpr std::int64_t MaximumYears = 99;
constexpr std::int64_t LargestStep = 100000;
constexpr std::size_t MaximumWords = 4;

struct Words {
  std::array<std::string_view, MaximumWords> word{};
  std::size_t count = 0;
};

std::optional<Words> split(std::string_view text) {
  Words words;
  while (!text.empty()) {
    if (words.count == MaximumWords) {
      return std::nullopt;
    }
    const std::size_t space = text.find(' ');
    words.word.at(words.count++) = text.substr(0, space);
    text = space == std::string_view::npos ? std::string_view{} : text.substr(space + 1);
  }
  return words;
}

std::optional<std::int64_t> number(std::string_view text, std::int64_t least, std::int64_t most) {
  const auto value = core::wholeNumber<std::int64_t>(text);
  return value && *value >= least && *value <= most ? value : std::nullopt;
}

std::optional<std::int64_t> targetMinute(const Words& words, const ruleset::GameClock& clock) {
  const std::int64_t now = ruleset::elapsedMinutes(clock);
  const std::int64_t minuteOfDay = now % MinutesPerDay;
  const std::string_view kind = words.word[0];
  if (words.count == 3 && kind == "to") {
    const std::int64_t daysPerYear = clock.rules().daysPerYear;
    const auto year = number(words.word[1], 1, LargestStep);
    const auto day = number(words.word[2], 1, daysPerYear);
    if (!year || !day) {
      return std::nullopt;
    }
    return ((((*year - 1) * daysPerYear) + *day - 1) * MinutesPerDay) + minuteOfDay;
  }
  if (words.count != 2) {
    return std::nullopt;
  }
  if (kind == "hour") {
    const auto hour = number(words.word[1], 0, ruleset::HoursPerDay - 1);
    return hour ? std::optional{now - minuteOfDay + (*hour * ruleset::MinutesPerHour)}
                : std::nullopt;
  }
  const auto step = number(words.word[1], -LargestStep, LargestStep);
  if (!step || (kind != "days" && kind != "hours")) {
    return std::nullopt;
  }
  return now + (*step * (kind == "days" ? MinutesPerDay : ruleset::MinutesPerHour));
}

} // namespace

core::Result<DateJump> readDateJump(std::string_view text, const ruleset::GameClock& clock) {
  std::optional<Words> words = split(text);
  DateJump jump;
  if (words && words->count > 0 && words->word.at(words->count - 1) == "ages") {
    jump.ages = true;
    --words->count;
  }
  const auto minute = words ? targetMinute(*words, clock) : std::nullopt;
  if (!minute) {
    return core::fail(core::formatMessage(BadJump, text));
  }
  if (*minute < 0 || *minute >= MaximumYears * clock.rules().daysPerYear * MinutesPerDay) {
    return core::fail(core::formatMessage(NoSuchDate, text, MaximumYears));
  }
  jump.minute = *minute;
  return jump;
}

bool canJumpToDate(const GameSession& session) {
  return session.playing() && session.world().clockShare() == ClockShare::Own;
}

core::Result<void> jumpToDate(GameSession& session, const DateJump& jump) {
  if (!canJumpToDate(session)) {
    return core::fail(std::string{SharedClock});
  }
  ruleset::GameClock& clock = session.clock();
  const std::int64_t now = ruleset::elapsedMinutes(clock);
  if (jump.ages && jump.minute < now) {
    return core::fail(std::string{NotBackwards});
  }
  auto activities = session.partner().activities();
  if (jump.ages) {
    activities.skipHours(static_cast<std::int32_t>((jump.minute - now) / ruleset::MinutesPerHour),
                         clock);
  }
  clock.restore(jump.minute * clock.rules().framesPerMinute, 0.0);
  if (!jump.ages) {
    const std::int64_t days = (jump.minute / MinutesPerDay) - (now / MinutesPerDay);
    activities.crossDays(days < 0 ? 1 : days, clock);
  }
  session.care().afterCommand();
  return {};
}

} // namespace dwe::session
