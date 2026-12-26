#include <CoreLog.hpp>
#include <PartnerGrowth.hpp>
#include <PartnerHealth.hpp>
#include <PartnerHunger.hpp>
#include <PartnerMood.hpp>
#include <PartnerSchedule.hpp>
#include <Traits.hpp>

#include <algorithm>
#include <cstdint>

#include "partner_constants.hpp"

namespace dwe::game::partner {

bool PartnerHunger::refuses(const ItemOffer& offer) {
  const bool refused = (offer.food && core_->careFree()) ||
                       core_->strategies().itemRefusal->refuses(
                           offer, core_->state, *core_->species, core_->care(), core_->random);
  if (refused) {
    core_->emit(EventKind::Refused);
  }
  return refused;
}

void PartnerHunger::eat(const FoodEffect& food, const ruleset::GameClock& clock) {
  core_->useClock(clock);
  applyFood(food);
  const ruleset::GameTime now = clock.time();
  answerHunger(food, now.hour, now.minute);
}

void PartnerHunger::applyFood(const FoodEffect& food) {
  // item.c: handleFood.
  const CareLimits& limits = core_->care().limits;
  const HungerRules& hunger = core_->care().hunger;
  const SpeciesCare& species = *core_->species;
  PartnerState& state = core_->state;
  std::int32_t energy = food.energy;
  std::int32_t happiness = food.happiness;
  std::int32_t sicknessPercent = food.sicknessPercent;
  const bool favorite = species.favoriteFood == food.item;
  if (favorite) {
    sicknessPercent = sicknessPercent * hunger.favoriteSicknessPercent / constants::Percent;
    energy = energy * hunger.favoriteEnergyPercent / constants::Percent;
    happiness += hunger.favoriteHappiness;
  }
  energy = ruleset::withPercent(energy, core_->traits.effects.foodFillPercent);
  state.hunger.energy = std::min(state.hunger.energy + energy, species.energyCap);
  state.mood.tiredness = std::max(state.mood.tiredness - food.tirednessRelief, 0);
  state.mood.happiness =
      std::min(state.mood.happiness + core_->happinessChange(happiness), limits.happinessMax);
  state.mood.discipline = std::min(state.mood.discipline + food.discipline, limits.disciplineMax);
  state.weight = std::clamp(state.weight + food.weight, limits.weightMin, limits.weightMax);
  --state.toilet.poopLevel;
  if (food.boost.hours > 0) {
    state.training.boost = {
        .stats = food.boost.stats,
        .value = food.boost.value,
        .frames = static_cast<std::int32_t>(food.boost.hours * core_->framesPerHour())};
  }
  PartnerHealth{*core_}.rollFoodSickness(sicknessPercent);
  state.life.remainingLifetime += food.lifetimeHours;
  PartnerGrowth{*core_}.addStatGains(food.permanentGain);
  if (favorite && food.meal && state.conditions.has(Condition::Hungry)) {
    PartnerGrowth{*core_}.addStatGains(hunger.favoriteGain);
  }
  PartnerStats& stats = state.stats;
  stats.currentHp = std::min(stats.currentHp + food.hpHeal, stats.base[Stat::Hp]);
  stats.currentMp = std::min(stats.currentMp + food.mpHeal, stats.base[Stat::Mp]);
}

void PartnerHunger::answerHunger(const FoodEffect& food, std::int32_t hour, std::int32_t minute) {
  // partner_impl.c: partnerHandleFoodFeed. Only a meal counts; a hungry partner that ate enough is
  // fed, one that was not hungry was overfed.
  if (!food.meal) {
    return;
  }
  PartnerState& state = core_->state;
  if (!state.conditions.has(Condition::Hungry)) {
    core_->changeMood(core_->care().hunger.overfed);
    return;
  }
  const bool fed = state.hunger.energy >= core_->species->energyThreshold;
  if (fed) {
    core_->changeMood(core_->care().hunger.fed);
    state.conditions.clear(Condition::Hungry);
    PartnerSchedule{*core_}.setFoodTimer(hour, minute);
    state.hunger.windowSteps = 0;
    core_->emit(EventKind::HungerWindowClosed, 1);
  }
  // A hungry partner that ate its favourite food, or enough, shows its joy (startAnimation 0xb).
  if (fed || core_->species->favoriteFood == food.item) {
    core_->emit(EventKind::Cheered);
  }
}

void PartnerHunger::keepEnergyInBounds(const ruleset::GameClock& clock) {
  // script_interp.c:846 scriptUpdateEnergyBoundaries.
  core_->useClock(clock);
  HungerState& hunger = core_->state.hunger;
  const SpeciesCare& species = *core_->species;
  if (hunger.energy > species.energyCap) {
    core::logDebug("[port:partner] scriptUpdateEnergyBoundaries (script_interp.c:848): energy {} "
                   "stops at the cap {}",
                   hunger.energy, species.energyCap);
    hunger.energy = species.energyCap;
  }
  if (!core_->state.conditions.has(Condition::Hungry) || hunger.energy < species.energyThreshold) {
    return;
  }
  const ruleset::GameTime now = clock.time();
  core::logDebug("[port:partner] scriptUpdateEnergyBoundaries (script_interp.c:851): energy {} "
                 "reached {}, hunger cleared",
                 hunger.energy, species.energyThreshold);
  core_->state.conditions.clear(Condition::Hungry);
  PartnerSchedule{*core_}.setFoodTimer(now.hour, now.minute);
  hunger.windowSteps = 0;
}

void PartnerHunger::tick(const FrameTime& time) {
  // partner_impl.c: tickHungerMechanics.
  const HungerRules& rules = core_->care().hunger;
  const ruleset::ClockRules& clock = core_->clockRules;
  HungerState& hunger = core_->state.hunger;
  const Conditions& conditions = core_->state.conditions;
  if (conditions.has(Condition::Hungry)) {
    if (every(time, rules.windowStepFrames)) {
      --hunger.windowSteps;
    }
  } else if (everyMinutes(time, 1, clock)) {
    --hunger.foodLevel;
  }
  if (hourly(time, clock)) {
    hunger.energy = std::max(hunger.energy - core_->species->energyUsage, 0);
  }
  if (!conditions.has(Condition::Hungry) && hunger.foodLevel <= 0) {
    hunger.windowSteps = core_->windowSteps(rules.windowMinutes);
    core_->setCondition(Condition::Hungry, EventKind::BecameHungry);
  }
  if (conditions.has(Condition::Hungry) && hunger.windowSteps <= 0) {
    closeHungerWindow(time.hour, time.minute);
  }
  if (hunger.energy <= 0) {
    if (everyMinutes(time, rules.starvingWeightLossMinutes, clock)) {
      core_->state.weight = std::max(core_->state.weight - 1, core_->care().limits.weightMin);
    }
    if (everyMinutes(time, 1, clock)) {
      ++hunger.emptyStomachMinutes;
    }
  }
  if (hunger.tiredHungerFrames >= rules.tiredHungerFrames && hourly(time, clock)) {
    hunger.foodLevel -= rules.tiredHungerMinutes;
  }
}

void PartnerHunger::closeHungerWindow(std::int32_t hour, std::int32_t minute) {
  PartnerSchedule{*core_}.setFoodTimer(hour, minute);
  core_->state.hunger.windowSteps = 0;
  core_->state.conditions.clear(Condition::Hungry);
  core_->emit(EventKind::HungerWindowClosed,
              core_->state.hunger.energy >= core_->species->energyThreshold ? 1 : 0);
  PartnerMood{*core_}.countCareMistake(CareMistakeCause::HungerWindow);
}

} // namespace dwe::game::partner
