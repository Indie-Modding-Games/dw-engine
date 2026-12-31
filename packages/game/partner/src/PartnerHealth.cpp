#include <PartnerHealth.hpp>
#include <Traits.hpp>

#include <algorithm>
#include <cstdint>

#include "partner_constants.hpp"

namespace dwe::game::partner {

bool PartnerHealth::cure(const CureEffect& cure) {
  // A fainted partner takes no medicine.
  PartnerState& state = core_->state;
  if (state.stats.currentHp == 0) {
    return false;
  }
  if (state.conditions.has(Condition::Injured) &&
      core_->random.below(constants::Percent) < cure.injuryPercent) {
    cureInjury();
  }
  if (state.conditions.has(Condition::Sick) &&
      core_->random.below(constants::Percent) < cure.sicknessPercent) {
    cureSickness();
    return true;
  }
  return false;
}

void PartnerHealth::fallSick() {
  if (core_->careFree()) {
    return;
  }
  core_->state.conditions.set(Condition::Sick);
  ++core_->state.health.timesSick;
  core_->state.health.sickHours = 1;
}

bool PartnerHealth::catchSickness() {
  if (core_->careFree() || core_->state.conditions.has(Condition::Sick)) {
    return false;
  }
  fallSick();
  core_->state.mood.happiness += core_->happinessChange(core_->care().sickness.onSickHappiness);
  core_->clampBoundaries();
  core_->emit(EventKind::GotSick);
  return true;
}

void PartnerHealth::cureInjury() {
  core_->state.conditions.clear(Condition::Injured);
  core_->state.health.injuredHours = 0;
}

void PartnerHealth::cureSickness() {
  core_->state.conditions.clear(Condition::Sick);
  core_->state.health.sickHours = 0;
  core_->state.mood.areaFrames = 0;
}

void PartnerHealth::rollFoodSickness(std::int32_t percent) {
  const std::int32_t roll = core_->random.below(constants::Percent);
  if (roll >= ruleset::withPercent(percent, core_->traits.effects.sicknessChancePercent) ||
      core_->state.conditions.has(Condition::Sick) || core_->careFree()) {
    return;
  }
  fallSick();
  if (core_->state.conditions.has(Condition::Injured)) {
    cureInjury();
  }
  core_->emit(EventKind::GotSick);
}

void PartnerHealth::loseLife() {
  LifeState& life = core_->state.life;
  --life.lives;
  core_->emit(EventKind::LostLife, life.lives);
  if (life.lives <= 0) {
    life.remainingLifetime = 0;
    die(LifePhase::DiedOtherwise);
  }
}

bool PartnerHealth::surviveLostLife() {
  LifeState& life = core_->state.life;
  if (core_->alive() || life.lives <= 0 || life.remainingLifetime <= 0) {
    return false;
  }
  life.phase = LifePhase::Alive;
  return true;
}

void PartnerHealth::die(LifePhase phase) {
  core_->state.life.phase = phase;
  core_->emit(EventKind::Died, phase == LifePhase::DiedNaturally ? 1 : 0);
}

void PartnerHealth::addLifetime(std::int32_t hours) {
  LifeState& life = core_->state.life;
  life.remainingLifetime = std::max(life.remainingLifetime + hours, 0);
}

void PartnerHealth::spendLifetime(std::int32_t hours) {
  LifeState& life = core_->state.life;
  life.remainingLifetime = std::max(life.remainingLifetime - hours, 0);
}

void PartnerHealth::loseUnhappyLifetime() {
  const UnhappyLifetime& unhappy = core_->life().unhappyLifetime;
  const std::int32_t happiness = core_->state.mood.happiness;
  if (happiness >= unhappy.happinessBelow) {
    return;
  }
  const std::int32_t hours =
      ((happiness - unhappy.happinessBelow) / -unhappy.happinessDivisor) + unhappy.extraHours;
  spendLifetime(hours);
}

bool PartnerHealth::inProtectedHour(std::int32_t hour) const {
  return core_->state.life.protectedHour == hour;
}

void PartnerHealth::tickDeath(const FrameTime& time, const CareContext& context) {
  // partner_impl.c: tickDeathCondition.
  // Only a story order leaves the lifetime below zero, to end it now: no hour protects from that.
  const std::int32_t lifetime = core_->state.life.remainingLifetime;
  const bool spared = lifetime == 0 && inProtectedHour(time.hour);
  if (spared || lifetime > 0 || !context.tamerIdle || !context.scriptIdle) {
    return;
  }
  core_->state.life.remainingLifetime = 0;
  die(LifePhase::DiedNaturally);
}

void PartnerHealth::tickSickness(const FrameTime& time, const CareContext& context) {
  // partner_impl.c: tickSicknessMechanics.
  const SicknessRules& rules = core_->care().sickness;
  PartnerState& state = core_->state;
  const bool wasSick = state.conditions.has(Condition::Sick);
  const bool hour = hourly(time, core_->clockRules);
  if (hour && !wasSick && state.sleep.sleepyHoursForSickness >= rules.missedSleepHours) {
    ++state.health.sicknessTries;
    if (core_->strategies().sicknessRoll->fallsSick(
            state, core_->care(), core_->traits.effects.sicknessChancePercent, core_->random)) {
      fallSick();
      state.mood.happiness += core_->happinessChange(rules.onSickHappiness);
      state.sleep.sleepyHoursForSickness = 0;
    }
  }
  if (hour && !wasSick && context.area == AreaResponse::Disliked &&
      state.mood.areaFrames > rules.dislikedAreaHours * core_->framesPerHour()) {
    fallSick();
    state.mood.areaFrames = 0;
  }
  if (hour && state.conditions.has(Condition::Sick)) {
    core_->changeMood(rules.hourlyPenalty);
  }
  if (!wasSick && state.health.sickHours > 0) {
    state.health.sickHours = 0;
  }
  if (hour) {
    state.health.sickHours += state.conditions.has(Condition::Sick) ? 1 : 0;
    state.health.injuredHours += state.conditions.has(Condition::Injured) ? 1 : 0;
  }
  if (!inProtectedHour(time.hour)) {
    tickLongIllness(wasSick, context);
  }
  if (!wasSick && state.conditions.has(Condition::Sick)) {
    core_->emit(EventKind::GotSick);
  }
}

void PartnerHealth::tickLongIllness(bool wasSick, const CareContext& context) {
  // What comes of a long injury or sickness.
  const SicknessRules& rules = core_->care().sickness;
  HealthState& health = core_->state.health;
  if (health.injuredHours >= rules.injuryHours && !wasSick && context.tamerIdle) {
    fallSick();
    cureInjury();
  }
  if (health.sickHours >= rules.untreatedHours && context.tamerIdle && context.scriptIdle &&
      core_->state.life.remainingLifetime != 0) {
    loseLife();
    health.sickHours = 0;
  }
}

void PartnerHealth::tickUnhappyLifetime(const FrameTime& time) {
  if (every(time, core_->life().unhappyLifetime.everyHours * core_->framesPerHour())) {
    loseUnhappyLifetime();
  }
}

} // namespace dwe::game::partner
