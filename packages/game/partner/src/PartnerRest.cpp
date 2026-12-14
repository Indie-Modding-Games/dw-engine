#include <PartnerDays.hpp>
#include <PartnerHealth.hpp>
#include <PartnerMood.hpp>
#include <PartnerRest.hpp>
#include <PartnerSchedule.hpp>
#include <PartnerToilet.hpp>

#include <algorithm>
#include <cstdint>

#include "partner_constants.hpp"

namespace dwe::game::partner {

bool PartnerRest::canSleep() const {
  return core_->alive() && core_->state.conditions.has(Condition::Sleepy);
}

void PartnerRest::sleep(ruleset::GameClock& clock, const SleepContext& context) {
  if (!canSleep()) {
    return;
  }
  core_->useClock(clock);
  const ruleset::GameTime before = clock.time();
  regenerateWhileAsleep(before.hour, before.minute, context);
  // partner_impl.c: handleSleeping.
  const std::int32_t hoursSlept = hoursUntilWake(before.hour);
  const SleepState& sleep = core_->state.sleep;
  const ruleset::ClockAdvance advance = clock.jumpTo(sleep.wakeHour, sleep.wakeMinute);
  PartnerDays{*core_}.addDays(advance.days, true);
  core_->state.evolution.hours += hoursSlept;
  PartnerHealth{*core_}.spendLifetime(hoursSlept);
  const ruleset::GameTime after = clock.time();
  wakeUp(after.hour, after.minute, hoursSlept);
  core_->emit(EventKind::Slept, hoursSlept);
}

void PartnerRest::loseRest(std::int32_t hp, std::int32_t mp, std::int32_t tiredness) {
  PartnerStats& stats = core_->state.stats;
  stats.currentHp = std::max(stats.currentHp - hp, 1);
  stats.currentMp = std::max(stats.currentMp - mp, 0);
  core_->state.mood.tiredness += tiredness;
  core_->clampBoundaries();
}

void PartnerRest::regainRest(std::int32_t hp, std::int32_t mp, std::int32_t tiredness) {
  PartnerStats& stats = core_->state.stats;
  stats.currentHp = std::min(stats.currentHp + std::max(hp, 0), stats.base[Stat::Hp]);
  stats.currentMp = std::min(stats.currentMp + std::max(mp, 0), stats.base[Stat::Mp]);
  core_->state.mood.tiredness -= std::max(tiredness, 0);
  core_->clampBoundaries();
}

void PartnerRest::tick(const FrameTime& time) {
  // partner_impl.c: tickSleepMechanics.
  const SleepRules& rules = core_->care().sleep;
  SleepState& sleep = core_->state.sleep;
  const bool wasSleepy = core_->state.conditions.has(Condition::Sleepy);
  if (everyMinutes(time, 1, core_->clockRules)) {
    sleep.tirednessCounter +=
        core_->state.mood.tiredness * rules.tirednessPercentPerMinute / constants::Percent;
  }
  if (!wasSleepy && sleep.tirednessCounter >= rules.tirednessThreshold &&
      everyMinutes(time, rules.awakeCutMinutes, core_->clockRules)) {
    cutAwakeTime();
  }
  if (wasSleepy) {
    const SleepyPenalty& penalty = PartnerSchedule{*core_}.sleepyPenalty();
    if (every(time, penalty.everyFrames)) {
      core_->state.mood.happiness += core_->happinessChange(penalty.happiness);
      core_->state.mood.discipline += penalty.discipline;
    }
    if (hourly(time, core_->clockRules) && time.hour != sleep.sleepyHour) {
      ++sleep.sleepyHoursForSickness;
      ++sleep.missedSleepHours;
    }
  }
  tickSleepiness(time, wasSleepy);
}

void PartnerRest::tickSleepiness(const FrameTime& time, bool wasSleepy) {
  const SleepState& sleep = core_->state.sleep;
  const bool pastWake = (sleep.sleepyHour < sleep.wakeHour && sleep.sleepyHour < time.hour &&
                         sleep.wakeHour <= time.hour) ||
                        (sleep.wakeHour < sleep.sleepyHour && time.hour < sleep.sleepyHour &&
                         sleep.wakeHour <= time.hour);
  if (core_->state.conditions.has(Condition::Sleepy) && pastWake) {
    missSleep();
  }
  if (wasSleepy) {
    return;
  }
  const bool bedtime = sleep.wakeHour < sleep.sleepyHour
                           ? time.hour >= sleep.sleepyHour || time.hour < sleep.wakeHour
                           : sleep.wakeHour > sleep.sleepyHour && time.hour >= sleep.sleepyHour &&
                                 time.hour < sleep.wakeHour;
  if (bedtime) {
    core_->setCondition(Condition::Sleepy, EventKind::BecameSleepy);
  }
}

void PartnerRest::cutAwakeTime() {
  // Tiredness brings bedtime forward by a cut of the time awake.
  SleepState& sleep = core_->state.sleep;
  const std::int32_t cutsPerHour = PartnerSchedule{*core_}.awakeCutsPerHour();
  --sleep.awakeCuts;
  sleep.tirednessCounter = 0;
  const std::int32_t cutsLost = (sleep.awakeHours * cutsPerHour) - sleep.awakeCuts;
  const std::int32_t hoursLate = (cutsLost / cutsPerHour) + (cutsLost % cutsPerHour != 0 ? 1 : 0);
  sleep.sleepyHour = sleep.wakeHour - sleep.asleepHours - hoursLate;
  if (sleep.sleepyHour < 0) {
    sleep.sleepyHour += constants::HoursPerDay;
  }
  sleep.sleepyMinute = (sleep.awakeCuts % cutsPerHour) * core_->care().sleep.awakeCutMinutes;
}

void PartnerRest::missSleep() {
  PartnerSchedule schedule{*core_};
  schedule.scheduleNextSleep();
  SleepState& sleep = core_->state.sleep;
  sleep.awakeCuts = sleep.awakeHours * schedule.awakeCutsPerHour();
  sleep.tirednessCounter = 0;
  core_->state.conditions.clear(Condition::Sleepy);
  PartnerMood mood{*core_};
  mood.countCareMistake(CareMistakeCause::MissedSleep);
  mood.rollTamerLevel(core_->care().sleep.missedSleepTamerLevelPercent, -1);
}

std::int32_t PartnerRest::hoursUntilWake(std::int32_t hour) const {
  const std::int32_t wake = core_->state.sleep.wakeHour;
  return hour < wake ? wake - hour : wake + (constants::HoursPerDay - hour);
}

void PartnerRest::regenerateWhileAsleep(std::int32_t hour, std::int32_t minute,
                                        const SleepContext& context) {
  // partner_impl.c: sleepRegen. A full night heals most of the HP and MP and the tiredness; a short
  // one less.
  const SleepRegeneration& rules = core_->care().sleep.regeneration;
  PartnerState& state = core_->state;
  std::int32_t hoursSlept = hoursUntilWake(hour);
  if (minute > 0 && hour != state.sleep.sleepyHour) {
    ++hoursSlept;
  }
  std::int32_t factor = hoursSlept * constants::Percent / std::max(state.sleep.asleepHours, 1);
  if (context.hasPillow) {
    factor = factor * rules.pillowPercent / constants::Percent;
  }
  if (context.area == AreaResponse::Liked) {
    factor = factor * rules.likedAreaPercent / constants::Percent;
  } else if (context.area == AreaResponse::Disliked) {
    factor = factor * rules.dislikedAreaPercent / constants::Percent;
  }
  PartnerStats& stats = state.stats;
  const std::int32_t maxHp = stats.base[Stat::Hp];
  const std::int32_t maxMp = stats.base[Stat::Mp];
  const std::int32_t healPercent = core_->random.below(rules.hpMpPercentRange) + rules.hpMpPercent;
  stats.currentHp += factor * (maxHp * healPercent / constants::Percent) / constants::Percent;
  stats.currentMp += factor * (maxMp * healPercent / constants::Percent) / constants::Percent;
  const std::int32_t restPercent =
      core_->random.below(rules.tirednessPercentRange) + rules.tirednessPercent;
  MoodState& mood = state.mood;
  mood.tiredness -=
      factor * (mood.tiredness * restPercent / constants::Percent) / constants::Percent;
  stats.currentHp = std::min(stats.currentHp, maxHp);
  stats.currentMp = std::min(stats.currentMp, maxMp);
  mood.tiredness = std::max(mood.tiredness, 0);
  state.weight -= core_->species->defaultWeight / rules.weightDivisor;
  state.weight = std::max(state.weight, core_->care().limits.weightMin);
}

void PartnerRest::wakeUp(std::int32_t hour, std::int32_t minute, std::int32_t hoursSlept) {
  PartnerSchedule schedule{*core_};
  schedule.scheduleNextSleep();
  PartnerState& state = core_->state;
  const bool wasHungry = state.conditions.has(Condition::Hungry);
  state.hunger.nextHungerHour = hour;
  schedule.setFoodTimer(hour, minute);
  state.hunger.windowSteps = 0;
  state.conditions.clear(Condition::Hungry);
  state.sleep.awakeCuts = state.sleep.awakeHours * schedule.awakeCutsPerHour();
  state.sleep.tirednessCounter = 0;
  state.sleep.sleepyHoursForSickness = 0;
  state.conditions.clear(Condition::Sleepy);
  state.life.protectedHour = hour;
  PartnerToilet{*core_}.leavePileOnWaking();
  if (wasHungry) {
    state.weight -= core_->care().sleep.hungryWeightLoss;
  }
  if (state.conditions.has(Condition::Sick)) {
    state.health.sickHours += hoursSlept;
    core_->changeMood(core_->care().sleep.sickPenalty);
  }
  if (state.conditions.has(Condition::Injured)) {
    state.health.injuredHours += hoursSlept;
    core_->changeMood(core_->care().sleep.injuredPenalty);
  }
}

} // namespace dwe::game::partner
