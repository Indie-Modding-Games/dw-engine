#pragma once

#include <GameClock.hpp>
#include <PartnerEffects.hpp>
#include <PartnerEvents.hpp>
#include <PartnerRules.hpp>
#include <PartnerSpecies.hpp>
#include <PartnerState.hpp>
#include <RulesetRandom.hpp>

#include <cstdint>
#include <optional>
#include <vector>

namespace dwe::game::partner {

// What every part of the partner shares: its rules and species, its random numbers, its state and
// the events since the session last took them. The parts (PartnerHunger, PartnerRest...) are views
// over it.
struct PartnerCore {
  const PartnerRules* rules = nullptr;
  const SpeciesTable* table = nullptr;
  const SpeciesCare* species = nullptr;
  ruleset::ClockRules clockRules{};
  ruleset::Random random{0};
  PartnerState state{};
  // The species the save keeps while an installed form stands in for it (D11).
  std::optional<PartnerStandIn> standIn{};
  std::vector<PartnerEvent> events{};

  [[nodiscard]] const CareRules& care() const { return rules->care; }
  [[nodiscard]] const LifeRules& life() const { return rules->life; }
  [[nodiscard]] const PartnerStrategies& strategies() const { return rules->strategies; }
  [[nodiscard]] bool alive() const { return state.life.phase == LifePhase::Alive; }
  [[nodiscard]] bool young() const { return species->level < Level::Rookie; }
  void useClock(const ruleset::GameClock& clock) { clockRules = clock.rules(); }
  [[nodiscard]] std::int64_t framesPerHour() const;
  // The hunger window steps that pass in these minutes.
  [[nodiscard]] std::int32_t windowSteps(std::int32_t minutes) const;

  void emit(EventKind kind, std::int32_t value = 0);
  // Sets a condition the partner did not have, with its event.
  void setCondition(Condition condition, EventKind event);
  void changeMood(const MoodChange& change);
  // partner_impl.c: tickConditionBoundaries.
  void clampBoundaries();
};

} // namespace dwe::game::partner
