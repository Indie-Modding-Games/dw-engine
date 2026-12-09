#include <algorithm>
#include <cstddef>
#include <utility>

#include "folder/BattleFormulas.hpp"
#include "folder/orders/orders.hpp"

namespace dwe::game::battle::folder {

namespace {

constexpr std::int32_t Hundred = 100;

std::int64_t scaled(const FolderRules& rules, std::int32_t stat) {
  return std::clamp(stat, 0, rules.statScale);
}

// `base` shortened by up to `cutPercent` at full `stat`, rounded to the nearest frame.
std::int32_t shortened(const FolderRules& rules, std::int32_t base, std::int32_t cutPercent,
                       std::int32_t stat) {
  const std::int64_t scale = static_cast<std::int64_t>(rules.statScale) * Hundred;
  const std::int64_t kept = scale - (cutPercent * scaled(rules, stat));
  return static_cast<std::int32_t>(((base * kept) + (scale / 2)) / scale);
}

std::optional<std::int32_t> beaten(const FolderRules& rules, std::int32_t special) {
  if (special < 0 || std::cmp_greater_equal(special, rules.damage.beats.size())) {
    return std::nullopt;
  }
  return rules.damage.beats[static_cast<std::size_t>(special)];
}

bool typeBeats(DigimonType attacker, DigimonType defender) {
  return (attacker == DigimonType::Vaccine && defender == DigimonType::Virus) ||
         (attacker == DigimonType::Virus && defender == DigimonType::Data) ||
         (attacker == DigimonType::Data && defender == DigimonType::Vaccine);
}

} // namespace

std::int32_t movementPercent(const FolderRules& rules, std::int32_t vel) {
  return rules.speed.movementMinPercent +
         static_cast<std::int32_t>(rules.speed.movementSpanPercent * scaled(rules, vel) /
                                   rules.statScale);
}

std::int32_t executionFrames(const FolderRules& rules, std::int32_t base, std::int32_t vel) {
  return shortened(rules, base, rules.speed.executionCutPercent, vel);
}

TechniqueTiming timingOf(const FolderRules& rules, const BattleMove& move) {
  if (const auto own = rules.timing.techniques.find(move.id);
      own != rules.timing.techniques.end()) {
    return own->second;
  }
  if (move.finisher) {
    return rules.timing.finisherTiming;
  }
  for (const TimingTier& tier : rules.timing.timingTiers) {
    if (move.mpCost <= tier.mpUpTo) {
      return tier.timing;
    }
  }
  return {.preparationFrames = rules.timing.preparationFrames,
          .recoveryFrames = rules.timing.recoveryFrames};
}

std::int32_t processingFrames(const FolderRules& rules, std::int32_t base,
                              std::int32_t intelligence) {
  return shortened(rules, base, rules.speed.processingCutPercent, intelligence);
}

std::int32_t elementPercent(const FolderRules& rules, std::int32_t moveSpecial,
                            const Specials& attacker, const Specials& defender) {
  std::int32_t percent = 0;
  const std::optional<std::int32_t> moveBeats = beaten(rules, moveSpecial);
  for (const std::optional<std::int32_t>& special : defender) {
    if (!special) {
      continue;
    }
    if (moveBeats == *special) {
      percent += rules.damage.elementPercent;
    }
    if (beaten(rules, *special) == moveSpecial && moveBeats != *special) {
      percent -= rules.damage.elementPercent;
    }
  }
  if (std::ranges::contains(attacker, std::optional<std::int32_t>{moveSpecial})) {
    percent += rules.damage.stabPercent;
  }
  return percent;
}

std::int32_t typePercent(const FolderRules& rules, DigimonType attacker, DigimonType defender) {
  if (typeBeats(attacker, defender)) {
    return rules.damage.typePercent;
  }
  if (typeBeats(defender, attacker)) {
    return -rules.damage.typePercent;
  }
  return 0;
}

std::int32_t damage(const FolderRules& rules, const DamageInputs& inputs) {
  const std::int64_t attackModifier =
      static_cast<std::int64_t>(inputs.attack) * rules.damage.attackPercent / Hundred;
  const std::int64_t modifiers =
      static_cast<std::int64_t>(inputs.power) * inputs.modifierPercent / Hundred;
  const std::int64_t base = static_cast<std::int64_t>(inputs.power) +
                            attackModifier + modifiers;
  const std::int64_t defense = scaled(rules, inputs.defense);
  if (inputs.covered) {
    const std::int64_t total = base - defense * rules.cover.defenseTimes;
    return static_cast<std::int32_t>(std::max(total, std::int64_t{0}));
  }
  const std::int64_t scale = std::max<std::int64_t>(rules.damage.defenseCurveScale, 1);
  const std::int64_t divisor = scale + defense;
  const std::int64_t total = (base * scale + divisor / 2) / divisor;
  return static_cast<std::int32_t>(std::max(total, std::int64_t{1}));
}

std::int32_t coverPercent(const FolderRules& rules, std::int32_t defense) {
  return static_cast<std::int32_t>(rules.cover.maxPercent * scaled(rules, defense) /
                                   rules.statScale);
}

std::int32_t barCapacity(const FolderRules& rules, std::int32_t defense) {
  return std::max(rules.bar.defenseTimes * std::max(defense, 0), 1);
}

std::int32_t statCutPercent(const FolderRules& rules, std::int32_t vel, std::int32_t defense) {
  const std::int64_t cut = (rules.bar.perStatCutPercent * scaled(rules, vel) / rules.statScale) +
                           (rules.bar.perStatCutPercent * scaled(rules, defense) / rules.statScale);
  return static_cast<std::int32_t>(std::min<std::int64_t>(cut, rules.bar.statCutCapPercent));
}

std::int32_t breakFrames(const FolderRules& rules, std::int32_t vel, std::int32_t defense) {
  return rules.bar.breakFrames * (Hundred - statCutPercent(rules, vel, defense)) / Hundred;
}

std::int32_t stanceDelayFrames(const FolderRules& rules, std::int32_t vel) {
  const std::int64_t cut =
      std::min<std::int64_t>(rules.stance.cutPercent * scaled(rules, vel) / rules.statScale,
                             rules.stance.cutPercent);
  return std::max(rules.stance.delayFrames * (Hundred - static_cast<std::int32_t>(cut)) / Hundred,
                  1);
}

std::int32_t barDrain(const FolderRules& rules, std::int32_t capacity, std::int32_t vel,
                      std::int32_t defense) {
  const std::int64_t frames =
      std::max<std::int64_t>(static_cast<std::int64_t>(rules.bar.drainFrames) *
                                 (Hundred - statCutPercent(rules, vel, defense)) / Hundred,
                             1);
  return static_cast<std::int32_t>((capacity + frames - 1) / frames);
}

std::int32_t brokenStat(const FolderRules& rules, std::int32_t stat) {
  return stat * (Hundred - rules.bar.breakDebuffPercent) / Hundred;
}

} // namespace dwe::game::battle::folder
