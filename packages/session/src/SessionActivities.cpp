#include <CoreLog.hpp>
#include <SessionActivities.hpp>
#include <SessionCare.hpp>
#include <SessionMessages.hpp>
#include <SessionParts.hpp>
#include <SessionWorldClock.hpp>

#include <algorithm>
#include <utility>

namespace dwe::session {

namespace {

bool isGuest(const SessionParts& parts) {
  return parts.world->clockShare() == ClockShare::Guest;
}

// A night with each of its rests changed by `part`.
template <class Night, class Part>
Night restsOf(const Night& night, Part part) {
  return {.start = night.start,
          .morning = night.morning,
          .hp = part(night.hp),
          .mp = part(night.mp),
          .tiredness = part(night.tiredness)};
}

} // namespace

SessionActivities::SessionActivities(SessionParts& parts) : parts_(&parts) {}

core::Result<void> SessionActivities::sleep(const game::partner::SleepContext& context) {
  if (auto slept = fallAsleep(context); !slept) {
    return slept;
  }
  wakeUp();
  return {};
}

bool SessionActivities::canSleep() const {
  return parts_->state->partner.rest().canSleep() || resumesNight();
}

bool SessionActivities::resumesNight() const {
  const SessionState& state = *parts_->state;
  return isGuest(*parts_) && brokenNight_ && state.partner.alive() &&
         state.clock.elapsedFrames() < brokenNight_->morning;
}

void SessionActivities::resumeNight() {
  SessionState& state = *parts_->state;
  const GuestNight night = *std::exchange(brokenNight_, std::nullopt);
  const std::int64_t now = state.clock.elapsedFrames();
  const std::int64_t length = night.morning - night.start;
  const std::int64_t ahead = std::clamp<std::int64_t>(night.morning - now, 0, length);
  GuestNight given = restsOf(night, [&](std::int32_t rest) {
    return length > 0 ? static_cast<std::int32_t>(rest * ahead / length) : 0;
  });
  given.start = now;
  core::logInfo("[coop] back to bed {} frames before the partner's morning: it gets that part of "
                "its rest back",
                ahead);
  state.partner.rest().regainRest(given.hp, given.mp, given.tiredness);
  state.clock.restore(night.morning, 0.0);
  guestNight_ = given;
  parts_->care->afterCommand();
}

core::Result<void> SessionActivities::fallAsleep(const game::partner::SleepContext& context) {
  SessionState& state = *parts_->state;
  if (!state.partner.rest().canSleep()) {
    if (resumesNight()) {
      resumeNight();
      return {};
    }
    return core::fail(std::string{messages::NotSleepy});
  }
  brokenNight_.reset();
  const game::partner::PartnerState before = state.partner.state();
  const std::int64_t start = state.clock.elapsedFrames();
  state.partner.rest().sleep(state.clock, context);
  guestNight_.reset();
  if (isGuest(*parts_)) {
    keepGuestNight(before, start);
  }
  parts_->care->afterCommand();
  return {};
}

void SessionActivities::keepGuestNight(const game::partner::PartnerState& before,
                                       std::int64_t start) {
  const game::partner::PartnerState& after = parts_->state->partner.state();
  guestNight_ = GuestNight{.start = start,
                           .morning = parts_->state->clock.elapsedFrames(),
                           .hp = after.stats.currentHp - before.stats.currentHp,
                           .mp = after.stats.currentMp - before.stats.currentMp,
                           .tiredness = before.mood.tiredness - after.mood.tiredness};
}

void SessionActivities::wakeEarly() {
  const std::optional<GuestNight> night = std::exchange(guestNight_, std::nullopt);
  if (!night || night->morning <= night->start) {
    return;
  }
  SessionState& state = *parts_->state;
  const ruleset::ClockRules& rules = state.clock.rules();
  const std::int64_t world =
      parts_->world->heardWorldFrames().value_or(state.clock.elapsedFrames());
  if (world >= night->morning - (WorldClockFollower::BackAfterMinutes * rules.framesPerMinute)) {
    return;
  }
  const std::int64_t length = night->morning - night->start;
  const std::int64_t slept = std::clamp<std::int64_t>(world - night->start, 0, length);
  core::logInfo("[coop] woke early after {} of {} frames of the night: the partner keeps that part "
                "of its rest",
                slept, length);
  GuestNight lost = restsOf(*night, [&](std::int32_t rest) {
    return static_cast<std::int32_t>(rest - (rest * slept / length));
  });
  lost.start = world;
  state.partner.rest().loseRest(lost.hp, lost.mp, lost.tiredness);
  brokenNight_ = lost;
  parts_->care->afterCommand();
}

void SessionActivities::wakeUp() {
  guestNight_.reset();
  for (const std::unique_ptr<SessionSystem>& system : parts_->desc.systems) {
    system->afterWakeUp(*parts_->owner);
  }
  parts_->care->afterCommand();
}

core::Result<game::partner::TrainingResult>
SessionActivities::train(const game::partner::TrainingRequest& request) {
  SessionState& state = *parts_->state;
  const bool shared = parts_->world->clockShare() != ClockShare::Own;
  game::partner::TrainingRequest session = request;
  session.sharedClock = session.sharedClock || shared;
  if (!shared) {
    auto trained = state.partner.activities().train(session, state.clock);
    parts_->care->afterCommand();
    return trained;
  }
  // The hour is the partner's own: its sleepiness and unhappy-lifetime checks read the partner's
  // time, the world's plus its lead before this course.
  SessionPartnerLead& lead = parts_->world->lead();
  ruleset::GameClock partnerTime = state.clock;
  const std::int64_t start = lead.trainingStart();
  if (start > partnerTime.elapsedFrames()) {
    partnerTime.restore(start, 0.0);
  }
  auto trained = state.partner.activities().train(session, partnerTime);
  if (trained) {
    lead.trained(start);
  }
  parts_->care->afterCommand();
  return trained;
}

} // namespace dwe::session
