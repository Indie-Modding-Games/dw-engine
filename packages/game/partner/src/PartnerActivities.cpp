#include <PartnerActivities.hpp>
#include <PartnerDays.hpp>
#include <PartnerGrowth.hpp>
#include <PartnerHealth.hpp>
#include <PartnerMessages.hpp>
#include <Traits.hpp>

#include <algorithm>
#include <cstdint>
#include <string>

#include "partner_constants.hpp"

namespace dwe::game::partner {

using messages::formatMessage;

void PartnerActivities::applyBattle(const BattleConsequences& battle, ruleset::GameClock& clock) {
  // tamer.c: startBattle, after the battle, with the numbers the battle system settled.
  core_->useClock(clock);
  PartnerState& state = core_->state;
  if (battle.injured && !state.conditions.has(Condition::Injured)) {
    core_->setCondition(Condition::Injured, EventKind::GotInjured);
  }
  core_->changeMood(battle.mood);
  state.evolution.battles += battle.battles;
  state.hunger.foodLevel += battle.foodChange;
  PartnerHealth health{*core_};
  for (std::int32_t life = 0; life < battle.livesLost && core_->alive(); ++life) {
    health.loseLife();
  }
  core_->clampBoundaries();
  passBattleTime(clock, battle);
}

void PartnerActivities::passTime(const PassedTime& passed) {
  PartnerState& state = core_->state;
  const Conditions& conditions = state.conditions;
  if (conditions.has(Condition::Sleepy)) {
    state.sleep.sleepyHoursForSickness += passed.hours;
    state.sleep.missedSleepHours += passed.hours;
  }
  if (conditions.has(Condition::Hungry)) {
    state.hunger.windowSteps -= passed.windowSteps;
  } else {
    state.hunger.foodLevel -= passed.foodMinutes;
  }
  if (conditions.has(Condition::NeedsToilet)) {
    state.toilet.urgeFrames -= passed.urgeFrames;
  } else {
    state.toilet.poopLevel -= passed.poopSteps;
  }
  state.health.injuredHours += conditions.has(Condition::Injured) ? passed.hours : 0;
  state.health.sickHours += conditions.has(Condition::Sick) ? passed.hours : 0;
}

void PartnerActivities::passBattleTime(ruleset::GameClock& clock,
                                       const BattleConsequences& battle) {
  // tamer.c: advanceBattleTime. A cup's fight takes no time: jumping to the minute already running
  // would be a jump to tomorrow's.
  if (battle.elapsedMinutes == 0) {
    return;
  }
  const ruleset::GameTime before = clock.time();
  const std::int32_t minutes =
      (before.hour * constants::MinutesPerHour) + before.minute + battle.elapsedMinutes;
  const std::int32_t hour = (minutes / constants::MinutesPerHour) % constants::HoursPerDay;
  const ruleset::ClockAdvance advance = clock.jumpTo(hour, minutes % constants::MinutesPerHour);
  PartnerDays{*core_}.addDays(advance.days, true);
  if (battle.hourCrossed) {
    ++core_->state.evolution.hours;
    PartnerHealth{*core_}.spendLifetime(battle.lifetimeHoursLost);
  }
  // advanceBattleTime takes 2 steps for its 20 minutes: the steps of
  // care.toilet.poop_step_minutes they cover.
  passTime({.hours = battle.hourCrossed ? 1 : 0,
            .windowSteps = core_->windowSteps(battle.elapsedMinutes),
            .foodMinutes = battle.elapsedMinutes,
            .urgeFrames = static_cast<std::int32_t>(battle.elapsedMinutes *
                                                    core_->clockRules.framesPerMinute),
            .poopSteps = battle.elapsedMinutes / core_->care().toilet.poopStepMinutes});
}

void PartnerActivities::skipHours(std::int32_t hours, const ruleset::GameClock& clock) {
  // partner_impl.c: skipHours, the later versions'.
  if (hours <= 0) {
    return;
  }
  core_->useClock(clock);
  PartnerState& state = core_->state;
  const std::int32_t hour = clock.time().hour;
  state.evolution.hours += hours;
  state.life.remainingLifetime -= hours;
  PartnerDays{*core_}.addDays((hour + hours) / constants::HoursPerDay, true);
  PartnerHealth health{*core_};
  for (std::int32_t check = unhappyChecksWhileSkipping(hour, hours); check > 0; --check) {
    health.loseUnhappyLifetime();
  }
  state.life.remainingLifetime = std::max(state.life.remainingLifetime, 0);
  state.hunger.energy -= core_->species->energyUsage;
  const std::int32_t minutes = hours * constants::MinutesPerHour;
  passTime(
      {.hours = hours,
       .windowSteps = core_->windowSteps(minutes),
       .foodMinutes = minutes,
       .urgeFrames = static_cast<std::int32_t>(core_->framesPerHour()),
       .poopSteps = hours * (constants::MinutesPerHour / core_->care().toilet.poopStepMinutes)});
}

void PartnerActivities::startWorldDay(const ruleset::GameClock& clock) {
  core_->useClock(clock);
  PartnerDays{*core_}.startDay(frameAt(clock.elapsedFrames(), core_->clockRules));
}

void PartnerActivities::crossDays(std::int64_t days, const ruleset::GameClock& clock) {
  core_->useClock(clock);
  // A bedtime left behind is no night awake: the schedule makes it sleepy again.
  core_->state.conditions.clear(Condition::Sleepy);
  PartnerDays{*core_}.addDays(days, false);
}

std::int32_t PartnerActivities::unhappyChecksWhileSkipping(std::int32_t hour,
                                                           std::int32_t hours) const {
  const std::int32_t every = core_->life().unhappyLifetime.everyHours;
  return ((hour + hours) / every) - (hour / every);
}

core::Result<TrainingResult> PartnerActivities::train(const TrainingRequest& request,
                                                      ruleset::GameClock& clock) {
  const TrainingRules& rules = core_->rules->training;
  const TrainingPlace* place = rules.findPlace(request.place);
  if (place == nullptr) {
    return core::fail(formatMessage(messages::UnknownPlace, request.place));
  }
  const TrainingCourse* course = place->findCourse(request.course);
  if (course == nullptr) {
    return core::fail(formatMessage(messages::UnknownCourse, request.place, request.course));
  }
  if (!core_->alive()) {
    return core::fail(std::string{messages::NotAlive});
  }
  core_->useClock(clock);
  // trn.c: the sessions as a baby or in-training count towards the practice bonus.
  if (place->countsPractice && request.countsPractice &&
      static_cast<std::int32_t>(core_->species->level) < rules.practiceLevelBelow) {
    ++core_->state.training.youngSessions[course->aptitude];
  }
  const StatBlock gains = PartnerGrowth{*core_}.addStatGains(
      core_->strategies().gainFormula->gains({.rules = rules,
                                              .course = *course,
                                              .state = core_->state,
                                              .species = *core_->species,
                                              .request = request}));
  passTrainingHour(*place, *course, clock, request.sharedClock);
  core_->emit(EventKind::Trained, 1);
  return TrainingResult{.gains = gains};
}

void PartnerActivities::passTrainingHour(const TrainingPlace& place, const TrainingCourse& course,
                                         ruleset::GameClock& clock, bool sharedClock) {
  // trn_reward.c: TRN_advanceTrainingTime (and TRN2_ for the second place).
  const TrainingRules& rules = core_->rules->training;
  PartnerState& state = core_->state;
  MoodState& mood = state.mood;
  mood.tiredness +=
      ruleset::withPercent(course.tiredness, core_->traits.effects.trainingTirednessPercent);
  state.hunger.energy -= course.energy;
  mood.happiness += core_->happinessChange(-course.happiness);
  if (mood.tiredness >= rules.overworkTiredness) {
    mood.happiness += core_->happinessChange(rules.overworkHappiness);
    mood.discipline += rules.overworkDiscipline;
  }
  // TRN_saveTrainingStartTime keeps the time the course started and TRN_advanceTrainingTime sets
  // the hour after it. The game time stands still while the course holds the field, so the time now
  // is the start's.
  // On a shared clock (co-op) the world's time goes on as it is: the hour is the partner's alone,
  // and a midnight is the world's to cross (each player's session would add one otherwise).
  const ruleset::GameTime before = clock.time();
  const std::int32_t hour = (before.hour + 1) % constants::HoursPerDay;
  if (!sharedClock) {
    const ruleset::ClockAdvance advance = clock.jumpTo(hour, before.minute);
    PartnerDays{*core_}.addDays(advance.days, true);
  }
  PartnerHealth health{*core_};
  if (hour % core_->life().unhappyLifetime.everyHours == 0) {
    health.loseUnhappyLifetime();
  }
  state.hunger.energy -= core_->species->energyUsage;
  passTime({.hours = 1,
            .windowSteps = core_->windowSteps(place.hungerWindowMinutes),
            .foodMinutes = place.foodMinutes,
            .urgeFrames = place.urgeFrames,
            .poopSteps = place.poopSteps});
  health.spendLifetime(1);
  ++state.evolution.hours;
  core_->clampBoundaries();
}

} // namespace dwe::game::partner
