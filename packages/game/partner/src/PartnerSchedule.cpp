#include <PartnerSchedule.hpp>
#include <Traits.hpp>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

#include "partner_constants.hpp"

namespace dwe::game::partner {

namespace {

// Whether the meal at index is the last of the day: the list's end or the -1 that ends it.
bool endsMealList(std::span<const std::int32_t> hours, std::size_t index) {
  return index + 1 == hours.size() || hours[index + 1] == constants::NoMealHour;
}

// The first meal of the day after hour, or tomorrow's first.
std::int32_t firstMealAfter(std::span<const std::int32_t> hours, std::int32_t hour) {
  for (std::size_t next = 0; next < hours.size(); ++next) {
    if (hour < hours[next]) {
      return hours[next];
    }
    if (endsMealList(hours, next)) {
      break;
    }
  }
  return hours[0];
}

} // namespace

const SleepPattern& PartnerSchedule::sleepPattern() const {
  const std::vector<SleepPattern>& patterns = core_->care().sleep.patterns;
  const auto index = std::min(static_cast<std::size_t>(std::max(core_->species->sleepPattern, 0)),
                              patterns.size() - 1);
  return patterns[index];
}

const SleepyPenalty& PartnerSchedule::sleepyPenalty() const {
  const SleepRules& rules = core_->care().sleep;
  if (core_->species->level == Level::Baby) {
    return rules.babySleepyPenalty;
  }
  if (core_->species->level == Level::InTraining) {
    return rules.inTrainingSleepyPenalty;
  }
  return rules.adultSleepyPenalty;
}

std::int32_t PartnerSchedule::awakeCutsPerHour() const {
  return static_cast<std::int32_t>(ruleset::MinutesPerHour) / core_->care().sleep.awakeCutMinutes;
}

void PartnerSchedule::setSleepTimes(std::int32_t hour) {
  // partner_impl.c: setSleepTimes.
  const SleepRules& rules = core_->care().sleep;
  const SleepPattern& pattern = sleepPattern();
  SleepState& sleep = core_->state.sleep;
  if (core_->young()) {
    const std::int32_t base =
        core_->species->level == Level::Baby ? rules.babyAwakeHours : rules.inTrainingAwakeHours;
    const std::int32_t awake = base + core_->random.below(rules.youngAwakeVariationHours + 1);
    sleep.sleepyHour = (hour + awake) % constants::HoursPerDay;
    sleep.sleepyMinute = 0;
    sleep.wakeHour = (sleep.sleepyHour + pattern.asleepHours) % constants::HoursPerDay;
    sleep.wakeMinute = 0;
    sleep.awakeHours = awake;
    sleep.asleepHours = pattern.asleepHours;
  } else {
    sleep.sleepyHour = pattern.sleepyHour;
    sleep.sleepyMinute = pattern.sleepyMinute;
    sleep.wakeHour = pattern.wakeHour;
    sleep.wakeMinute = pattern.wakeMinute;
    sleep.awakeHours = pattern.awakeHours;
    sleep.asleepHours = pattern.asleepHours;
  }
  const std::int32_t later = laterHours(sleep.asleepHours);
  sleep.sleepyHour = (sleep.sleepyHour + later) % constants::HoursPerDay;
  sleep.awakeHours += later;
  sleep.asleepHours -= later;
  sleep.awakeCuts = sleep.awakeHours * awakeCutsPerHour();
  sleep.sleepyHoursForSickness = 0;
  sleep.tirednessCounter = 0;
}

void PartnerSchedule::scheduleNextSleep() {
  SleepState& sleep = core_->state.sleep;
  if (core_->young()) {
    sleep.sleepyHour = (sleep.wakeHour + sleep.awakeHours) % constants::HoursPerDay;
    sleep.sleepyMinute = 0;
    sleep.wakeHour = (sleep.sleepyHour + sleep.asleepHours) % constants::HoursPerDay;
    sleep.wakeMinute = 0;
    return;
  }
  const SleepPattern& pattern = sleepPattern();
  sleep.sleepyHour =
      (pattern.sleepyHour + laterHours(pattern.asleepHours)) % constants::HoursPerDay;
  sleep.sleepyMinute = pattern.sleepyMinute;
  sleep.wakeHour = pattern.wakeHour;
  sleep.wakeMinute = pattern.wakeMinute;
}

std::int32_t PartnerSchedule::laterHours(std::int32_t asleepHours) const {
  return std::clamp(core_->traits.effects.sleepLaterHours, 0, std::max(asleepHours - 1, 0));
}

std::int32_t PartnerSchedule::nextAdultMealHour(std::int32_t hour) const {
  // partner_impl.c: setFoodTimer, the later versions' search: after the meal it last set, then the
  // first meal of the day still to come, then the first of tomorrow. -1 ends the list.
  const auto& hours = core_->species->hungerHours;
  const std::int32_t current = core_->state.hunger.nextHungerHour;
  const std::int32_t after = std::max(hour, current);
  for (std::size_t index = 0; index < hours.size(); ++index) {
    if (after < hours[index]) {
      return hours[index];
    }
    if (endsMealList(hours, index)) {
      return firstMealAfter(hours, hour);
    }
  }
  return hours[0];
}

void PartnerSchedule::setFoodTimer(std::int32_t hour, std::int32_t minute) {
  // partner_impl.c: setFoodTimer.
  const HungerRules& rules = core_->care().hunger;
  const Level level = core_->species->level;
  std::int32_t next = 0;
  if (level == Level::Baby || level == Level::InTraining) {
    const std::int32_t interval =
        level == Level::Baby ? rules.babyIntervalHours : rules.inTrainingIntervalHours;
    next = ((hour / interval) * interval) + interval;
    if (next >= constants::HoursPerDay) {
      next -= constants::HoursPerDay;
    }
  } else {
    next = nextAdultMealHour(hour);
  }
  HungerState& hunger = core_->state.hunger;
  hunger.nextHungerHour = next;
  if (hour <= next) {
    hunger.foodLevel = ((next - hour) * constants::MinutesPerHour) - minute;
  } else {
    hunger.foodLevel = ((constants::HoursPerDay - hour) * constants::MinutesPerHour) +
                       (next * constants::MinutesPerHour) - minute;
  }
}

void PartnerSchedule::resetCare(std::int32_t hour, std::int32_t minute) {
  PartnerState& state = core_->state;
  state.toilet.poopLevel = core_->poopInterval();
  state.toilet.urgeFrames = constants::NoUrge;
  state.toilet.wildPoopDue = false;
  state.mood.tiredness = 0;
  state.mood.subTiredness = 0;
  state.hunger.tiredHungerFrames = 0;
  state.health = {};
  state.mood.areaFrames = 0;
  setFoodTimer(hour, minute);
  state.hunger.windowSteps = constants::NoWindow;
  state.hunger.emptyStomachMinutes = 0;
  state.weight = core_->species->defaultWeight;
  state.evolution.careMistakes = 0;
  state.evolution.battles = 0;
}

void PartnerSchedule::startCare(std::int32_t hour, std::int32_t minute) {
  PartnerState& state = core_->state;
  state.conditions.clearAll();
  setSleepTimes(hour);
  state.sleep.missedSleepHours = 0;
  resetCare(hour, minute);
  state.mood.discipline = core_->care().start.discipline;
  state.mood.happiness = core_->care().start.happiness;
  state.life.remainingLifetime = core_->life().lifetimeHours;
  state.life.age = 0;
  state.life.lives = core_->life().lives;
  state.life.protectedHour.reset();
  state.life.phase = LifePhase::Alive;
  state.evolution.hours = 0;
}

} // namespace dwe::game::partner
