#include <CareFrame.hpp>
#include <PartnerCore.hpp>
#include <Traits.hpp>

#include <algorithm>
#include <cstdint>

namespace dwe::game::partner {

namespace {

void holdCareFree(PartnerState& state, const SpeciesCare& species, const CareLimits& limits) {
  state.conditions.clearAll();
  state.mood.discipline = limits.disciplineMax;
  state.mood.tiredness = 0;
  state.mood.subTiredness = 0;
  state.hunger.energy = std::max(species.energyCap, 0);
  state.toilet.urgeFrames = -1;
  state.toilet.wildPoopDue = false;
}

} // namespace

std::int64_t PartnerCore::framesPerHour() const {
  return partner::framesPerHour(clockRules);
}

std::int32_t PartnerCore::windowSteps(std::int32_t minutes) const {
  return static_cast<std::int32_t>(minutes * clockRules.framesPerMinute /
                                   care().hunger.windowStepFrames);
}

void PartnerCore::emit(EventKind kind, std::int32_t value) {
  events.push_back({.kind = kind, .value = value});
}

void PartnerCore::setCondition(Condition condition, EventKind event) {
  if (careFree() || state.conditions.has(condition)) {
    return;
  }
  state.conditions.set(condition);
  emit(event);
}

void PartnerCore::changeMood(const MoodChange& change) {
  state.mood.happiness += happinessChange(change.happiness);
  state.mood.discipline += change.discipline;
  state.mood.tiredness += change.tiredness;
}

std::int32_t PartnerCore::happinessChange(std::int32_t change) const {
  return change < 0 ? ruleset::withPercent(change, traits.effects.happinessLossPercent) : change;
}

std::int32_t PartnerCore::poopInterval() const {
  return ruleset::withPercent(species->poopInterval, traits.effects.toiletIntervalPercent);
}

void PartnerCore::clampBoundaries() {
  const CareLimits& limits = care().limits;
  MoodState& mood = state.mood;
  mood.happiness = std::clamp(mood.happiness, limits.happinessMin, limits.happinessMax);
  mood.discipline = std::clamp(mood.discipline, 0, limits.disciplineMax);
  mood.tiredness = std::clamp(mood.tiredness, 0, limits.tirednessMax);
  state.hunger.energy = std::clamp(state.hunger.energy, 0, std::max(species->energyCap, 0));
  state.weight = std::clamp(state.weight, limits.weightMin, limits.weightMax);
  if (careFree()) {
    holdCareFree(state, *species, limits);
  }
}

} // namespace dwe::game::partner
