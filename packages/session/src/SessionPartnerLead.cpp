#include <CoreLog.hpp>
#include <SessionPartnerLead.hpp>
#include <SessionParts.hpp>

#include <algorithm>

namespace dwe::session {

SessionPartnerLead::SessionPartnerLead(SessionParts& parts) : parts_(&parts) {}

std::int64_t SessionPartnerLead::framesPerHour() const {
  return static_cast<std::int64_t>(parts_->state->clock.rules().framesPerMinute) *
         ruleset::MinutesPerHour;
}

void SessionPartnerLead::reset(bool shared) {
  shared_ = shared;
  livedUntil_ = 0;
  daysUntil_ = 0;
  courseFrom_.reset();
  courseAwarded_ = false;
}

void SessionPartnerLead::holdForCourse(bool held) {
  if (held == courseHeld_) {
    return;
  }
  courseHeld_ = held;
  if (!shared_) {
    return;
  }
  const std::int64_t now = parts_->state->clock.elapsedFrames();
  if (held) {
    courseFrom_ = livedUntil_;
    courseAwarded_ = false;
    livedUntil_ = std::max(livedUntil_, now) + framesPerHour();
    return;
  }
  if (courseFrom_ && !courseAwarded_) {
    core::logInfo("[coop] a course let go without its award gives its partner's hour back");
    livedUntil_ = std::max(*courseFrom_, now);
  }
  courseFrom_.reset();
}

std::int64_t SessionPartnerLead::leadFrames() const {
  if (!shared_) {
    return 0;
  }
  return std::max<std::int64_t>(livedUntil_ - parts_->state->clock.elapsedFrames(), 0);
}

std::int32_t SessionPartnerLead::leadMinutes() const {
  const std::int64_t perMinute = parts_->state->clock.rules().framesPerMinute;
  if (perMinute <= 0) {
    return 0;
  }
  return static_cast<std::int32_t>((leadFrames() + perMinute - 1) / perMinute);
}

ruleset::ClockAdvance SessionPartnerLead::unlived(const ruleset::ClockAdvance& advance) const {
  const std::int64_t now = parts_->state->clock.elapsedFrames();
  if (livedUntil_ <= now - advance.frames) {
    return advance;
  }
  ruleset::ClockAdvance rest = advance;
  rest.frames = std::max<std::int64_t>(now - livedUntil_, 0);
  return rest;
}

void SessionPartnerLead::startSkippedDays(const ruleset::ClockAdvance& advance,
                                          const ruleset::ClockAdvance& care) {
  SessionState& state = *parts_->state;
  const std::int64_t now = state.clock.elapsedFrames();
  const std::int64_t perDay = framesPerHour() * ruleset::HoursPerDay;
  const std::int64_t from = std::max(now - advance.frames, daysUntil_);
  const std::int64_t to = now - care.frames;
  daysUntil_ = std::max(daysUntil_, now);
  if (perDay <= 0 || to <= from || !state.playing) {
    return;
  }
  for (std::int64_t midnight = ((from / perDay) + 1) * perDay; midnight <= to; midnight += perDay) {
    ruleset::GameClock then = state.clock;
    then.restore(midnight, 0.0);
    core::logInfo("[coop] the world's midnight at frame {} starts the partner's day while it leads "
                  "the world",
                  midnight);
    state.partner.activities().startWorldDay(then);
  }
}

void SessionPartnerLead::livedTo(std::int64_t frame) {
  livedUntil_ = std::max(livedUntil_, frame);
  daysTo(frame);
}

void SessionPartnerLead::daysTo(std::int64_t frame) {
  daysUntil_ = std::max(daysUntil_, frame);
}

std::int64_t SessionPartnerLead::trainingStart() const {
  if (courseHeld_) {
    return livedUntil_ - framesPerHour();
  }
  return std::max(livedUntil_, parts_->state->clock.elapsedFrames());
}

void SessionPartnerLead::trained(std::int64_t start) {
  if (courseHeld_) {
    courseAwarded_ = true;
  } else {
    livedUntil_ = start + framesPerHour();
  }
}

} // namespace dwe::session
