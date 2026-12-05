#include <CoreLog.hpp>
#include <SessionField.hpp>
#include <SessionHostClock.hpp>
#include <SessionPartnerLead.hpp>
#include <SessionParts.hpp>

#include <utility>

namespace dwe::session {

ruleset::ClockAdvance joined(const ruleset::ClockAdvance& first,
                             const ruleset::ClockAdvance& second) {
  return {.frames = first.frames + second.frames,
          .minutes = first.minutes + second.minutes,
          .hours = first.hours + second.hours,
          .days = first.days + second.days,
          .years = first.years + second.years};
}

void SessionHostClock::reset() {
  stoodFrames_ = 0;
  jumpFrames_ = 0;
}

void SessionHostClock::runPastHeldPlayer(ruleset::GameClock& clock, double realSeconds) {
  stoodFrames_ += clock.advance(realSeconds).frames;
  ran_ = clock.running() && clock.speed() > 0.0;
}

ruleset::ClockAdvance SessionHostClock::liveStood(SessionParts& parts, SessionPartnerLead& lead) {
  const std::int64_t owed = std::exchange(stoodFrames_, 0);
  SessionState& state = *parts.state;
  if (owed <= 0 || !state.playing) {
    return {};
  }
  const ruleset::GameClock& clock = state.clock;
  const std::int64_t now = clock.elapsedFrames();
  const std::int64_t framesPerHour = clock.rules().framesPerMinute * ruleset::MinutesPerHour;
  const std::int64_t hours = framesPerHour > 0 ? owed / framesPerHour : 0;
  const std::int64_t frames = owed - (hours * framesPerHour);
  core::logInfo("[coop] the host's partner lives the {} frames the world ran while its player was "
                "held",
                owed);
  if (hours > 0) {
    ruleset::GameClock then = clock;
    then.restore(now - owed, 0.0);
    state.partner.activities().skipHours(static_cast<std::int32_t>(hours), then);
  }
  ruleset::GameClock replay = clock;
  replay.restore(now - frames, 0.0);
  const ruleset::ClockAdvance lived = replay.advanceFrames(frames);
  state.partner.tick(clock, lived, parts.field->careContext());
  lead.daysTo(now);
  return lived;
}

ruleset::ClockAdvance SessionHostClock::advance(ruleset::GameClock& clock, double realSeconds,
                                                bool host) {
  ruleset::ClockAdvance advance = clock.advance(realSeconds);
  if (host && jumpFrames_ > 0) {
    core::logInfo("[coop] every player is busy: the world's clock jumps {} frames", jumpFrames_);
    advance = joined(advance, clock.advanceFrames(std::exchange(jumpFrames_, 0)));
  }
  return advance;
}

} // namespace dwe::session
