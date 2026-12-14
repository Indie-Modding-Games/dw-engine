#include <PartnerView.hpp>

#include <algorithm>

namespace dwe::session {

float CareMeter::fill() const {
  if (max <= min) {
    return 0.0F;
  }
  const auto span = static_cast<float>(max - min);
  return std::clamp(static_cast<float>(value - min) / span, 0.0F, 1.0F);
}

namespace {

PartnerMeters metersOf(const game::partner::Partner& partner,
                       const game::partner::CareRules& rules) {
  const game::partner::PartnerState& state = partner.state();
  const game::partner::CareLimits& limits = rules.limits;
  const game::partner::NeedGauges gauges = game::partner::needGaugesOf(
      state, partner.species(), rules, partner.traits().effects.toiletIntervalPercent);
  return {
      .happiness = {.value = state.mood.happiness,
                    .min = limits.happinessMin,
                    .max = limits.happinessMax},
      .discipline = {.value = state.mood.discipline, .min = 0, .max = limits.disciplineMax},
      .tiredness = {.value = state.mood.tiredness, .min = 0, .max = limits.tirednessMax},
      .energy = {.value = state.hunger.energy, .min = 0, .max = partner.species().energyCap},
      .weight = {.value = state.weight, .min = limits.weightMin, .max = limits.weightMax},
      .virusBar = {.value = state.toilet.virusBar, .min = 0, .max = rules.toilet.virusBarLimit},
      .minutesToMeal = state.hunger.foodLevel,
      .stepsToToilet = state.toilet.poopLevel,
      .hungerGauge = {.value = gauges.hunger.value, .min = 0, .max = gauges.hunger.max},
      .toiletGauge = {.value = gauges.toilet.value, .min = 0, .max = gauges.toilet.max},
  };
}

} // namespace

PartnerView viewOf(const game::partner::Partner& partner, const game::partner::CareRules& rules) {
  const game::partner::PartnerState& state = partner.state();
  return {
      .species = state.species,
      .nickname = {},
      .level = partner.species().level,
      .alive = partner.alive(),
      .ageDays = state.life.age,
      .lives = state.life.lives,
      .lifetimeHoursLeft = state.life.remainingLifetime,
      .stats = state.stats.base,
      .currentHp = state.stats.currentHp,
      .currentMp = state.stats.currentMp,
      .meters = metersOf(partner, rules),
      .conditions = state.conditions,
      .needDeadlines = {},
      .scoldCounts = state.mood.scoldBoost == game::partner::ScoldBoost::Ready,
      .record = {.careMistakes = state.evolution.careMistakes,
                 .battles = state.evolution.battles,
                 .evolutionHours = state.evolution.hours},
      .schedule = {.wakeHour = state.sleep.wakeHour,
                   .wakeMinute = state.sleep.wakeMinute,
                   .sleepyHour = state.sleep.sleepyHour,
                   .sleepyMinute = state.sleep.sleepyMinute},
  };
}

} // namespace dwe::session
