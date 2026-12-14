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

// The species traits in force, oldest form first, and what they change together.
struct PartnerTraits {
  std::vector<ruleset::TraitInForce> held;
  ruleset::TraitEffects effects;
};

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
  // Computed, never saved (PartnerLineage::refreshTraits).
  PartnerTraits traits{};

  [[nodiscard]] const CareRules& care() const { return rules->care; }
  [[nodiscard]] const LifeRules& life() const { return rules->life; }
  [[nodiscard]] const PartnerStrategies& strategies() const { return rules->strategies; }
  [[nodiscard]] bool alive() const { return state.life.phase == LifePhase::Alive; }
  [[nodiscard]] bool young() const { return species->level < Level::Rookie; }
  [[nodiscard]] bool careFree() const { return species != nullptr && species->careFree; }
  void useClock(const ruleset::GameClock& clock) { clockRules = clock.rules(); }
  [[nodiscard]] std::int64_t framesPerHour() const;
  // The hunger window steps that pass in these minutes.
  [[nodiscard]] std::int32_t windowSteps(std::int32_t minutes) const;

  void emit(EventKind kind, std::int32_t value = 0);
  // Sets a condition the partner did not have, with its event; a care-free partner gets none.
  void setCondition(Condition condition, EventKind event);
  void changeMood(const MoodChange& change);
  // A happiness change as the traits leave it: a loss scaled by happiness_loss_percent.
  [[nodiscard]] std::int32_t happinessChange(std::int32_t change) const;
  // The species' steps between two needs of the toilet, as the traits leave them.
  [[nodiscard]] std::int32_t poopInterval() const;
  // partner_impl.c: tickConditionBoundaries. A care-free partner is held with no need, no
  // tiredness, a full stomach and full discipline.
  void clampBoundaries();
};

} // namespace dwe::game::partner
