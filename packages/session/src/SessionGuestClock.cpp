#include <CoreLog.hpp>
#include <SessionGuestClock.hpp>
#include <SessionPartnerLead.hpp>
#include <SessionParts.hpp>

namespace dwe::session {

void SessionGuestClock::reset() {
  follower_.reset();
  followed_ = false;
  jumped_ = false;
}

bool SessionGuestClock::ahead(const ruleset::GameClock& clock) const {
  const ruleset::ClockRules& rules = clock.rules();
  return follower_.follow(clock.elapsedFrames(), rules.framesPerSecond, rules.framesPerMinute)
      .backTo.has_value();
}

std::optional<double> SessionGuestClock::secondsAhead(const ruleset::GameClock& clock) const {
  const ruleset::ClockRules& rules = clock.rules();
  return follower_.waitSeconds(clock.elapsedFrames(), rules.framesPerSecond, rules.framesPerMinute);
}

std::optional<std::int64_t> SessionGuestClock::worldFrames(const ruleset::GameClock& clock) const {
  return follower_.worldFrames(clock.rules().framesPerSecond);
}

ruleset::ClockAdvance SessionGuestClock::follow(SessionParts& parts, SessionPartnerLead& lead,
                                                double realSeconds) {
  ruleset::GameClock& clock = parts.state->clock;
  if (!follower_.heard()) {
    // Before the host's first word the guest's clock runs on its own, from the host's world it
    // started with.
    return clock.advance(realSeconds);
  }
  const ruleset::ClockRules& rules = clock.rules();
  const ClockFollow step =
      follower_.follow(clock.elapsedFrames(), rules.framesPerSecond, rules.framesPerMinute);
  const bool first = !std::exchange(followed_, true);
  jumped_ = jumped_ || first || step.backTo || step.skippedHours > 0;
  if (step.backTo) {
    core::logInfo("[coop] the guest's clock goes back to the world's: frame {} to {}",
                  clock.elapsedFrames(), *step.backTo);
    lead.livedTo(clock.elapsedFrames());
    clock.restore(*step.backTo, 0.0);
    return {};
  }
  return skipHours(parts, lead, step, first);
}

ruleset::ClockAdvance SessionGuestClock::skipHours(SessionParts& parts, SessionPartnerLead& lead,
                                                   const ClockFollow& step, bool first) {
  ruleset::GameClock& clock = parts.state->clock;
  const auto framesPerHour =
      static_cast<std::int64_t>(clock.rules().framesPerMinute) * ruleset::MinutesPerHour;
  if (step.skippedHours > 0 && lead.leadFrames() > 0) {
    // A partner ahead of the world plays its lead as frames: what it lived already is not paid
    // twice (an all-busy jump of the world, or the host's sleep while the partner leads). The
    // whole hours past the lead are skipped, as they are for a partner without one.
    const std::int64_t frames = (step.skippedHours * framesPerHour) + step.frames;
    lead.skipPast(frames);
    return clock.advanceFrames(frames);
  }
  if (step.skippedHours > 0) {
    // The host slept or a story skipped time: the guest's partner skips those hours as a script's
    // time skip does (partner_impl.c: skipHours), and does not live them frame by frame. The first
    // word only sets the guest's clock: its partner was not in that world for those hours (#459).
    core::logInfo("[coop] the world {} {} hours: the guest's clock follows",
                  first ? "is ahead by" : "skipped", step.skippedHours);
    if (parts.state->playing && !first) {
      parts.state->partner.activities().skipHours(step.skippedHours, clock);
    }
    clock.restore(clock.elapsedFrames() + (step.skippedHours * framesPerHour),
                  clock.pendingFrames());
    lead.livedTo(clock.elapsedFrames());
  }
  return clock.advanceFrames(step.frames);
}

} // namespace dwe::session
