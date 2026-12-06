#include <SessionField.hpp>
#include <SessionParts.hpp>
#include <SessionWorldClock.hpp>

namespace dwe::session {

namespace {

// The co-op host's own script holds only its player: the world's clock runs on for the others while
// its partner stands (T7).
bool heldByOwnScript(const game::field::Field* field, bool courseHeld) {
  return !courseHeld && field != nullptr && field->stage().holds().heldByScript() &&
         !field->actors().timing().gameTimeRan() && !field->transition().mapChangePending();
}

bool heldByOwnMapChange(const game::field::Field* field, bool courseHeld, bool roamsFree) {
  return roamsFree && !courseHeld && field != nullptr && field->transition().fadeProtected() &&
         !field->actors().timing().gameTimeRan();
}

} // namespace

SessionWorldClock::SessionWorldClock(SessionParts& parts) : parts_(&parts), lead_(parts) {}

void SessionWorldClock::shareClock(ClockShare share) {
  if (share == share_) {
    return;
  }
  share_ = share;
  lead_.reset(share != ClockShare::Own);
  guest_.reset();
  host_.reset();
}

void SessionWorldClock::hearWorldClock(const WorldTime& time) {
  if (share_ == ClockShare::Guest) {
    guest_.hear(time);
  }
}

bool SessionWorldClock::aheadOfWorld() const {
  return share_ == ClockShare::Guest && guest_.ahead(parts_->state->clock);
}

std::optional<double> SessionWorldClock::secondsAheadOfWorld() const {
  if (share_ != ClockShare::Guest) {
    return std::nullopt;
  }
  return guest_.secondsAhead(parts_->state->clock);
}

std::optional<std::int64_t> SessionWorldClock::heardWorldFrames() const {
  return guest_.worldFrames(parts_->state->clock);
}

WorldTime SessionWorldClock::worldTime() const {
  const ruleset::GameClock& clock = parts_->state->clock;
  return {.elapsedFrames = clock.elapsedFrames(), .running = host_.ran(), .speed = clock.speed()};
}

void SessionWorldClock::jumpWorld(std::int32_t minutes) {
  if (share_ != ClockShare::Host || minutes <= 0) {
    return;
  }
  host_.jump(static_cast<std::int64_t>(minutes) * parts_->state->clock.rules().framesPerMinute);
}

void SessionWorldClock::tickHeldPlayer(double realSeconds) {
  if (share_ == ClockShare::Host) {
    host_.runPastHeldPlayer(parts_->state->clock, realSeconds);
  }
}

ClockStep SessionWorldClock::advance(double realSeconds) {
  // The field stops game time during a map change (tamer.c: stopGameTime); without a field it
  // always runs. In co-op a training course holds its player only: the world's clock runs on
  // (apps/docs/architecture/coop-training.md). On the co-op host a script of its own holds only its
  // player: the world's clock runs on for the others while its partner stands (T7); a guest's
  // clock follows the world's through its own talk the same way.
  SessionState& state = *parts_->state;
  const bool shared = share_ != ClockShare::Own;
  const bool courseHeld = lead_.heldForCourse();
  const bool timeRuns = state.field == nullptr || state.field->actors().timing().gameTimeRan() ||
                        (shared && courseHeld);
  const bool hostHeld = share_ == ClockShare::Host &&
                        (heldByOwnScript(state.field, courseHeld) ||
                         heldByOwnMapChange(state.field, courseHeld, host_.roamsFree()));
  ClockStep step{.advance = {}, .stood = {}, .timeRuns = timeRuns};
  if (hostHeld) {
    host_.runPastHeldPlayer(state.clock, realSeconds);
    return step;
  }
  if (timeRuns) {
    step.stood = host_.liveStood(*parts_, lead_);
  }
  step.advance = runClock(realSeconds, timeRuns);
  host_.setRan(timeRuns && state.clock.running() && state.clock.speed() > 0.0);
  return step;
}

ruleset::ClockAdvance SessionWorldClock::runClock(double realSeconds, bool timeRuns) {
  SessionState& state = *parts_->state;
  if (share_ != ClockShare::Guest) {
    return timeRuns ? host_.advance(state.clock, realSeconds, share_ == ClockShare::Host)
                    : ruleset::ClockAdvance{};
  }
  guest_.pass(realSeconds);
  if (timeRuns) {
    return guest_.follow(*parts_, lead_, realSeconds);
  }
  if (heldByOwnScript(state.field, lead_.heldForCourse()) && guest_.heard()) {
    host_.addStood(guest_.follow(*parts_, lead_, realSeconds).frames);
  }
  return {};
}

} // namespace dwe::session
