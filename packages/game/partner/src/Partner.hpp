#pragma once

#include <PartnerActivities.hpp>
#include <PartnerCore.hpp>
#include <PartnerGrowth.hpp>
#include <PartnerHealth.hpp>
#include <PartnerHunger.hpp>
#include <PartnerLineage.hpp>
#include <PartnerMood.hpp>
#include <PartnerRest.hpp>
#include <PartnerToilet.hpp>

#include <cstdint>
#include <optional>
#include <utility>
#include <vector>

namespace dwe::game::partner {

// The partner: its state and the care, life and training rules that change it
// (apps/docs/reference/care.md). Time comes from ruleset::GameClock: tick runs the care rules on
// every frame the clock crossed, so a fast-forward of days does the same as playing them. Commands
// come from the player (feed, scold, sleep...) and from the session (battles, time skips,
// evolution) through the part they belong to (hunger(), rest(), activities()...); a new or a loaded
// game starts through lineage(). What happened comes out as events.
class Partner {
public:
  // The rules, the species and the random numbers are the partner's for its lifetime; the seed
  // makes a raising repeatable.
  Partner(const PartnerRules& rules, const SpeciesTable& species, std::uint64_t seed)
      : core_{.rules = &rules, .table = &species, .random = ruleset::Random{seed}} {}

  // New rules after a ruleset change; the state stays.
  void setRules(const PartnerRules& rules) {
    core_.rules = &rules;
    lineage().refreshTraits();
  }

  // The partner's random numbers, for the session's save: a loaded game rolls what the saved one
  // would.
  [[nodiscard]] auto& random(this auto& self) { return self.core_.random; }
  [[nodiscard]] const PartnerState& state() const { return core_.state; }
  // The species the save keeps while an installed form stands in for it (PartnerLineage::restore).
  [[nodiscard]] const std::optional<PartnerStandIn>& standingInFor() const { return core_.standIn; }
  [[nodiscard]] const SpeciesCare& species() const { return *core_.species; }
  [[nodiscard]] bool alive() const { return core_.alive(); }
  [[nodiscard]] const PartnerTraits& traits() const { return core_.traits; }

  // Runs the care rules on the frames an advance of the clock crossed (clock.advance or
  // advanceFrames; not jumpTo, which the commands that skip time do themselves).
  void tick(const ruleset::GameClock& clock, const ruleset::ClockAdvance& advance,
            const CareContext& context);
  // The events since the last call.
  [[nodiscard]] std::vector<PartnerEvent> takeEvents() { return std::exchange(core_.events, {}); }
  // The events since the last takeEvents, left in place: what the systems that run before the
  // routing look at.
  [[nodiscard]] const std::vector<PartnerEvent>& pendingEvents() const { return core_.events; }

  [[nodiscard]] PartnerHunger hunger() { return PartnerHunger{core_}; }
  [[nodiscard]] PartnerToilet toilet() { return PartnerToilet{core_}; }
  [[nodiscard]] PartnerRest rest() { return PartnerRest{core_}; }
  [[nodiscard]] PartnerMood mood() { return PartnerMood{core_}; }
  [[nodiscard]] PartnerHealth health() { return PartnerHealth{core_}; }
  [[nodiscard]] PartnerActivities activities() { return PartnerActivities{core_}; }
  [[nodiscard]] PartnerGrowth growth() { return PartnerGrowth{core_}; }
  [[nodiscard]] PartnerLineage lineage() { return PartnerLineage{core_}; }

private:
  PartnerCore core_;
};

} // namespace dwe::game::partner
