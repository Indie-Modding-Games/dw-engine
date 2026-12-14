#include <BattleExtraRules.hpp>
#include <BattleRules.hpp>

#include <algorithm>
#include <cstdint>

#include "mechanics/decisions/usability.hpp"

namespace dwe::game::battle {

namespace {

constexpr std::int32_t Hundred = 100;

} // namespace

// An ordinary technique's power for an offense - defense difference (battle_main.c:
// BTL_calculateDamage): the difference kept within the cap, then the ruleset's extras past it
// (battle_extras stat_scaling, none in the original's): the offense's bounded tail, and the
// defense's curve above its knee and the offense.
std::int64_t ordinaryPower(const BattleRules& rules, std::int32_t power, std::int32_t offense,
                           std::int32_t defense) {
  const DamageRules& damage = rules.damage;
  const StatScalingRules& scaling = rules.extras.statScaling;
  const std::int32_t boundary = std::max(scaling.defenseKnee, offense);
  const bool curved = scaling.defenseScale > 0 && defense > boundary;
  const std::int32_t raw = offense - (curved ? boundary : defense);
  const std::int32_t difference = std::clamp(raw, -damage.differenceCap, damage.differenceCap);
  std::int64_t result = power + (static_cast<std::int64_t>(difference) * power / damage.powerScale);
  if (scaling.offenseTailDivisor > 0 && raw > damage.differenceCap) {
    const std::int64_t excess = raw - damage.differenceCap;
    result += power * excess / ((excess + scaling.offenseTailHalf) * scaling.offenseTailDivisor);
  }
  if (curved) {
    result = result * scaling.defenseScale / (scaling.defenseScale + (defense - boundary));
  }
  return result;
}

// A ruleset's least gain of a won battle (battle_extras win_stat_gain; none in the original's): a
// share of the strongest enemy's stat.
std::int32_t winMinimum(const WinStatGainRules& rule, std::int32_t strongest, std::int32_t factor) {
  if (!rule.on) {
    return 0;
  }
  return std::max(rule.atLeast, static_cast<std::int32_t>(static_cast<std::int64_t>(strongest) *
                                                          factor / rule.divisor));
}

// A ruleset's enemy_variety (battle_extras; off in the original's): a weak move it began last
// weighs less, and so does waiting (an empty slot), down to its minimum.
void varyWeights(const EnemyVarietyRules& variety, const MoveCatalog& moves, const Fighter& self,
                 std::array<std::int32_t, EquippedSlots>& weights) {
  if (!variety.on) {
    return;
  }
  for (std::size_t slot = 0; slot < EquippedSlots; ++slot) {
    std::int32_t& weight = weights.at(slot);
    const std::optional<MoveRef> equipped = self.moves.at(slot);
    if (!equipped) {
      weight = weight > 0
                   ? std::max(weight * variety.emptySlotPercent / Hundred, variety.emptySlotMin)
                   : weight;
    } else if (equipped == self.lastMove && moves.at(*equipped).power < variety.weakPowerBelow) {
      weight = weight * variety.repeatPercent / Hundred;
    }
  }
}

} // namespace dwe::game::battle
