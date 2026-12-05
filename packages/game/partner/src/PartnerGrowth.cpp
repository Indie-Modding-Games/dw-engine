#include <CoreAssert.hpp>
#include <PartnerGrowth.hpp>

#include <algorithm>
#include <cstdint>
#include <utility>

namespace dwe::game::partner {

StatBlock PartnerGrowth::addStatGains(const StatBlock& gains) {
  // The approved cap of every gain, then each stat's limit (item.c: addWithLimit; evl.c:
  // EVL_clampBaseStats).
  const CareLimits& limits = core_->care().limits;
  StatBlock capped;
  for (const Stat stat : AllStats) {
    capped[stat] = std::min(gains[stat], limits.statGainMax);
    const std::int32_t limit =
        stat == Stat::Hp || stat == Stat::Mp ? limits.hpMpMax : limits.statMax;
    core_->state.stats.base[stat] = std::min(core_->state.stats.base[stat] + capped[stat], limit);
  }
  return capped;
}

void PartnerGrowth::takeStoryChange(PartnerState changed) {
  DWE_ASSERT(changed.species == core_->state.species);
  core_->state = std::move(changed);
}

} // namespace dwe::game::partner
