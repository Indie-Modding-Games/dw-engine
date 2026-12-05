#pragma once

#include <PartnerCore.hpp>

#include <cstdint>

namespace dwe::game::partner {

// What the evolution, battle, fishing and story systems write into the partner: its stats, its
// weight, the evolution counters and the virus form's backup.
class PartnerGrowth {
public:
  explicit PartnerGrowth(PartnerCore& core) : core_(&core) {}

  // Sets the stats as given, with no cap (a battle's HP and MP); raises go through addStatGains.
  void setStats(const PartnerStats& stats) { core_->state.stats = stats; }
  // Raises the stats by these gains (an evolution's, a battle's): each gain stops at
  // care.limits.stat_gain_max and each stat at its limit. Gives the gains after their cap.
  // Training, food and rebirth raise through it too.
  StatBlock addStatGains(const StatBlock& gains);
  // The evolution counters the evolution system resets.
  void setEvolutionCounters(const EvolutionCounters& counters) {
    core_->state.evolution = counters;
  }
  // The weight an evolution gives the new form (evl.c: EVL_applyEvolution).
  void setWeight(std::int32_t weight) { core_->state.weight = weight; }
  // What the evolution system keeps on entering the virus form, and the virus bar starting again.
  void setVirusBackup(const VirusBackup& backup) { core_->state.virusBackup = backup; }
  void restartVirusBar() { core_->state.toilet.virusBar = 0; }
  // The player landed a fish while it watched (fish.c: PARTNER_PARA.fishCaught++).
  void countFishCaught() { ++core_->state.evolution.fishCaught; }
  // A story order changed the partner's numbers or conditions in place (script_interp.c:
  // scriptInstruction28to3F, scriptInstruction64to7E): the species stays and nothing else runs.
  void takeStoryChange(PartnerState changed);

private:
  PartnerCore* core_;
};

} // namespace dwe::game::partner
