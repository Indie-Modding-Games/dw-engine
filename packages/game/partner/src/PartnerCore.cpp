#include <CareFrame.hpp>
#include <PartnerCore.hpp>

#include <algorithm>
#include <cstdint>

namespace dwe::game::partner {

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
  if (state.conditions.has(condition)) {
    return;
  }
  state.conditions.set(condition);
  emit(event);
}

void PartnerCore::changeMood(const MoodChange& change) {
  state.mood.happiness += change.happiness;
  state.mood.discipline += change.discipline;
  state.mood.tiredness += change.tiredness;
}

void PartnerCore::clampBoundaries() {
  const CareLimits& limits = care().limits;
  MoodState& mood = state.mood;
  mood.happiness = std::clamp(mood.happiness, limits.happinessMin, limits.happinessMax);
  mood.discipline = std::clamp(mood.discipline, 0, limits.disciplineMax);
  mood.tiredness = std::clamp(mood.tiredness, 0, limits.tirednessMax);
  state.hunger.energy = std::clamp(state.hunger.energy, 0, std::max(species->energyCap, 0));
  state.weight = std::clamp(state.weight, limits.weightMin, limits.weightMax);
}

} // namespace dwe::game::partner
