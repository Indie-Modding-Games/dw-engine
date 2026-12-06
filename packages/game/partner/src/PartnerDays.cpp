#include <PartnerDays.hpp>
#include <PartnerMood.hpp>

#include <algorithm>
#include <cstdint>

namespace dwe::game::partner {

void PartnerDays::stepClock(const FrameTime& time) {
  if (!hourly(time, core_->clockRules)) {
    return;
  }
  ++core_->state.evolution.hours;
  --core_->state.life.remainingLifetime;
  if (time.frameOfDay == 0) {
    startDay(time);
  }
}

void PartnerDays::startDay(const FrameTime& time) {
  LifeState& life = core_->state.life;
  ++life.age;
  life.remainingLifetime = std::max(life.remainingLifetime, 0);
  core_->emit(EventKind::NewDay, 1);
  if (time.day % core_->clockRules.daysPerYear != 0) {
    return;
  }
  // A new year: a happy partner may raise the tamer's level, an unhappy one lower it.
  const YearRules& year = core_->care().year;
  const std::int32_t happiness = core_->state.mood.happiness;
  PartnerMood mood{*core_};
  if (happiness == year.happyHappiness) {
    mood.rollTamerLevel(year.happyTamerLevelPercent, 1);
  } else if (happiness < 0) {
    mood.rollTamerLevel(year.unhappyTamerLevelPercent, -1);
  }
}

void PartnerDays::addDays(std::int64_t days, bool ages) {
  if (days <= 0) {
    return;
  }
  if (ages) {
    core_->state.life.age += static_cast<std::int32_t>(days);
  }
  core_->emit(EventKind::NewDay, static_cast<std::int32_t>(days));
}

} // namespace dwe::game::partner
