#include <GameSession.hpp>
#include <SessionParts.hpp>
#include <SessionPerks.hpp>
#include <SessionProgress.hpp>
#include <SessionRuleBook.hpp>

#include <algorithm>

namespace dwe::session {

namespace {

constexpr std::int32_t Percent = 100;
constexpr std::int64_t MinutesPerHour = 60;

} // namespace

ruleset::PerkKnobs perksInForce(const GameSession& session) {
  return session.rules().sessionRules().perks.at(session.progress().tamer().level);
}

std::int32_t WalkClock::step(bool moved, std::int64_t minutesCrossed) {
  moved_ = moved_ || moved;
  if (minutesCrossed <= 0) {
    return 0;
  }
  if (moved_) {
    minutes_ += minutesCrossed;
  }
  moved_ = false;
  const auto hours = static_cast<std::int32_t>(minutes_ / MinutesPerHour);
  minutes_ %= MinutesPerHour;
  return hours;
}

std::int32_t regainOf(std::int32_t max, std::int32_t percent) {
  if (max <= 0 || percent <= 0) {
    return 0;
  }
  return std::max(static_cast<std::int32_t>(std::int64_t{max} * percent / Percent), 1);
}

SessionPerks::SessionPerks(SessionParts& parts) : parts_(&parts) {}

void SessionPerks::tick(const ruleset::ClockAdvance& advance) {
  const std::int32_t hours = walk_.step(playerMoved(), advance.minutes);
  const std::int32_t percent = perksInForce(*parts_->owner).moveRegenPercentPerHour;
  game::partner::Partner& partner = parts_->state->partner;
  if (hours == 0 || percent <= 0 || !partner.alive()) {
    return;
  }
  const game::partner::StatBlock& max = partner.state().stats.base;
  partner.rest().regainRest(regainOf(max[game::partner::Stat::Hp], percent) * hours,
                            regainOf(max[game::partner::Stat::Mp], percent) * hours, 0);
}

void SessionPerks::afterRebirth() {
  const std::int32_t hours = perksInForce(*parts_->owner).birthLifetimeHours;
  if (hours > 0) {
    parts_->state->partner.health().addLifetime(hours);
  }
}

bool SessionPerks::playerMoved() {
  const game::field::Field* field = parts_->state->field;
  if (field == nullptr || field->terrain().mapId().empty()) {
    lastPosition_.reset();
    return false;
  }
  const std::string& map = field->terrain().mapId();
  const glm::vec3 position = field->actors().host().state().position;
  const bool moved = lastPosition_ && lastMap_ == map && *lastPosition_ != position;
  if (lastMap_ != map) {
    lastMap_ = map;
  }
  lastPosition_ = position;
  return moved;
}

} // namespace dwe::session
