#include "core/aftermath.hpp"

#include <Traits.hpp>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <optional>
#include <string>
#include <vector>

namespace dwe::game::battle {

namespace {

constexpr std::int32_t Hundred = 100;
constexpr std::int32_t MinutesPerHour = 60;
// Crossing an hour costs the partner an hour of its lifetime (tamer.c: advanceBattleTime).
constexpr std::int32_t LifetimeHoursPerHour = 1;

// apps/docs/architecture/coop-combat.md §4.8: a co-op partner knocked out for good while its team
// won gets up with 1 HP and loses some happiness, with no stat gains (an engine addition).
constexpr std::int32_t KnockedOutHp = 1;
constexpr std::int32_t KnockedOutHappiness = -10;

// One partner of the players' side as the rewards read it: its fighter, its setup, its care values
// and what it did.
struct PartnerSide {
  const Fighter& fighter;
  const Combatant& combatant;
  const PartnerCondition& condition;
  const BattleCounters& counters;
};

StatValues statsOf(const CombatStats& stats) {
  return {stats.maxHp, stats.maxMp, stats.offense, stats.defense, stats.speed, stats.brain};
}

// battle_ui.c: battleStatsGainsAndDrops: each stat gains by how strong the strongest enemy was, and
// when that gives nothing, by a chance from what the partner did.
StatValues statGains(const BattleState& state, const PartnerSide& side, const BattleRules& rules,
                     ruleset::Random& random) {
  const RewardRules& rewards = rules.rewards;
  const Fighter& partner = side.fighter;
  const StatValues partnerStats = statsOf(partner.startStats);
  const std::size_t enemies = state.enemyCount();
  const std::int32_t factor = rewards.enemyFactors.at(enemies - 1);
  StatValues gains{};
  for (std::size_t stat = 0; stat < StatCount; ++stat) {
    std::int32_t strongest = 0;
    for (FighterId id = 1; id <= enemies; ++id) {
      strongest = std::max(strongest, statsOf(state.fighters[id].startStats).at(stat));
    }
    const std::int32_t mine = partnerStats.at(stat);
    const std::int32_t scale = mine == 0 ? rewards.partnerScale : mine * rewards.partnerScale;
    if (strongest >= mine) {
      gains.at(stat) = (scale + (strongest * factor) - 1) / scale;
    } else if (random.below(Hundred) < strongest * factor * Hundred / scale) {
      gains.at(stat) = 1;
    }
    gains.at(stat) =
        std::max(gains.at(stat), winMinimum(rules.extras.winStatGain, strongest, factor));
  }
  const StatGainFallback& fallback = rewards.fallback;
  const BattleCounters& counters = side.counters;
  const std::int32_t maxHp = std::max(partner.stats.maxHp, 1);
  const std::int32_t hpLost = partner.combatant.hp - partner.hp;
  const StatValues chances{
      hpLost * fallback.hpLostPercent / maxHp,
      counters.attacks * fallback.attacks,
      counters.attacks * fallback.attacks,
      counters.bigHits * fallback.bigHits,
      (counters.blocks * fallback.blocks) + (hpLost * fallback.speedHpLostPercent / maxHp),
      (counters.attacks * fallback.brainAttacks) + (counters.bigHits * fallback.brainBigHits)};
  for (std::size_t stat = 0; stat < StatCount; ++stat) {
    if (gains.at(stat) == 0 && random.below(Hundred) < chances.at(stat)) {
      gains.at(stat) = 1;
    }
  }
  return gains;
}

std::vector<Drop> drops(const BattleSetup& setup, const BattleState& state,
                        const RewardRules& rules, ruleset::Random& random) {
  std::vector<Drop> items;
  if (std::ranges::find(rules.noDropMaps, setup.map) != rules.noDropMaps.end()) {
    return items;
  }
  // The enemies follow the partner in the fighters, in the setup's order.
  for (std::size_t index = 0; index < setup.enemies.size(); ++index) {
    const Combatant& enemy = setup.enemies[index];
    if (enemy.dropChance > random.below(Hundred) && enemy.dropItem) {
      const std::size_t fighter = index + 1;
      items.push_back({.item = *enemy.dropItem,
                       .species = enemy.species,
                       .position = fighter < state.fighters.size()
                                       ? state.fighters[fighter].position
                                       : enemy.position});
    }
  }
  return items;
}

// battle_ui.c: handleBattleEndBox, handleBattleInjury.
bool injured(const PartnerSide& side, ruleset::Random& random) {
  if (side.condition.injured || !side.counters.partnerHit) {
    return false;
  }
  const Fighter& partner = side.fighter;
  const std::int32_t hpPercent = Hundred * partner.hp / std::max(partner.stats.maxHp, 1);
  return random.below(Hundred) < ruleset::withPercent(side.condition.tiredness - hpPercent,
                                                      side.combatant.traits.injuryChancePercent);
}

// battle_hud.c: BTL_appendCommandLearnedText: the brain at the start plus its raise reaches a
// menu; when the brain was below that menu, the entries it adds to the one before are learned.
// Only the highest menu reached counts, and the first (brain 0) teaches nothing.
std::vector<MenuEntry> commandsLearned(const std::vector<MenuTier>& menus, std::int32_t before,
                                       std::int32_t after) {
  std::size_t reached = menus.size();
  for (std::size_t index = 0; index < menus.size(); ++index) {
    if (menus[index].brain > 0 && menus[index].brain <= after) {
      reached = index;
    }
  }
  if (reached == menus.size() || before >= menus[reached].brain) {
    return {};
  }
  std::vector<MenuEntry> learned;
  for (const MenuEntry entry : menus[reached].entries) {
    if (reached == 0 || !std::ranges::contains(menus[reached - 1].entries, entry)) {
      learned.push_back(entry);
    }
  }
  return learned;
}

// battle_hud.c: BTL_appendMPBonusText: the same for the MP discounts by brain, highest first.
std::int32_t mpDiscountLearned(const std::vector<MpDiscount>& discounts, std::int32_t before,
                               std::int32_t after) {
  const auto reached = std::ranges::find_if(
      discounts, [after](const MpDiscount& discount) { return discount.brain <= after; });
  if (reached == discounts.end() || before >= reached->brain) {
    return 0;
  }
  return reached->percent;
}

// battle_ui.c: battleMoveLearning: one of the enemy techniques seen, of the partner's specials and
// in its species' list, by the move's chance for that special.
std::vector<std::string> learnedMoves(const PartnerSide& side, const BattleState& state,
                                      const MoveCatalog& moves, std::optional<std::int32_t> fixed,
                                      ruleset::Random& random) {
  const Combatant& partner = side.combatant;
  const std::vector<std::string>& known = side.condition.knownMoves;
  std::vector<MoveRef> candidates;
  for (const MoveRef ref : state.seenMoves) {
    const BattleMove& move = moves.at(ref);
    if (std::ranges::find(known, move.id) != known.end()) {
      continue;
    }
    const auto special =
        std::ranges::find(partner.specials, std::optional<std::int32_t>{move.special});
    if (special == partner.specials.end()) {
      continue;
    }
    if (std::ranges::find(partner.speciesMoves, std::optional<std::string>{move.id}) ==
        partner.speciesMoves.end()) {
      continue;
    }
    const auto slot = static_cast<std::size_t>(std::distance(partner.specials.begin(), special));
    std::int32_t chance = fixed.value_or(move.learnChances ? move.learnChances->at(slot) : 0);
    if (chance > 0) {
      chance += partner.traits.learnRollBonus + partner.learnRollBonus;
    }
    if (chance > random.below(Hundred)) {
      candidates.push_back(ref);
    }
  }
  if (candidates.empty()) {
    return {};
  }
  const MoveRef learned = candidates.at(
      static_cast<std::size_t>(random.below(static_cast<std::int32_t>(candidates.size()))));
  std::vector<std::string> ids{moves.at(learned).id};
  for (const MoveRef paired : moves.learnedWith(learned)) {
    if (std::ranges::find(known, moves.at(paired).id) == known.end()) {
      ids.push_back(moves.at(paired).id);
    }
  }
  return ids;
}

// partner_impl.c: handlePostBattleTiredness: after a victory or a flight.
void addPostBattleTiredness(BattleResult& result, const Fighter& partner,
                            const BattleRules& rules) {
  const ConsequenceRules& rule = rules.consequences;
  result.care.tiredness += rule.afterBattleTiredness;
  const std::int32_t maxMp = partner.stats.maxMp;
  if (maxMp > 0 &&
      partner.mp < maxMp - (maxMp * (Hundred - rule.mpTirednessBelowPercent) / Hundred)) {
    const std::int32_t spent = maxMp - partner.mp;
    result.care.tiredness += spent * rule.mpTirednessScale / maxMp;
  }
  result.foodChange += rule.afterBattleFood;
}

} // namespace

namespace {

// The bits the beaten enemies leave: an enemy that evolved mid-fight leaves its new form's.
std::int32_t wonBits(const BattleSetup& setup, const BattleState& state) {
  std::int32_t bits = 0;
  for (std::size_t index = 0; index < setup.enemies.size(); ++index) {
    const Combatant& enemy = setup.enemies[index];
    const Combatant& fought = state.fighters.at(index + 1).combatant;
    bits += state.wildEvolution && fought.species != enemy.species ? fought.bits : enemy.bits;
  }
  return bits;
}

// The bits a won battle pays: won_bits' percent of the enemies' bits, times the player's battle
// bits option, never past what a count of bits holds (the bag's own cap applies on top).
std::int32_t scaledBits(std::int32_t bits, std::int32_t percent, std::int32_t multiplier) {
  const std::int64_t scaled =
      static_cast<std::int64_t>(bits) * percent / Hundred * std::max<std::int64_t>(multiplier, 1);
  return static_cast<std::int32_t>(
      std::min<std::int64_t>(scaled, std::numeric_limits<std::int32_t>::max()));
}

// The scaled won bits, then the partner's perk change.
std::int32_t partnerBits(const BattleSetup& setup, const BattleState& state,
                         const PartnerSide& side, const BattleRules& rules) {
  const auto bits =
      scaledBits(wonBits(setup, state), rules.extras.wonBits.percent, setup.bitsMultiplier);
  return ruleset::withPercent(bits, side.combatant.wonBitsPercent);
}

// What the battle leaves one partner: the team's outcome, the partner's own `personal` one (it ran
// off or was knocked out in a co-op battle that went on), and with `world` the bits, drops and
// recruit too. The rolls go in the original's order.
BattleResult settlePartner(Outcome outcome, const BattleSetup& setup, const BattleState& state,
                           const PartnerSide& side, bool world, const BattleRules& rules,
                           const MoveCatalog& moves, ruleset::Random& random) {
  const Fighter& partner = side.fighter;
  const ConsequenceRules& consequences = rules.consequences;
  BattleResult result;
  result.outcome = outcome;
  result.frames = state.frame;
  result.partnerHp = partner.hp;
  result.partnerMp = partner.mp;
  result.counters = side.counters;
  result.kind = setup.kind;
  result.partnerSpecies = side.combatant.species;
  result.departure = partner.departure;
  // std_main.c: STD_deinitializeCombat: a tournament match leaves the partner as it ends, no more;
  // nor does a versus match (vs_combat.c: VS__deinitializeCombat).
  if (setup.kind == BattleKind::Tournament || setup.kind == BattleKind::Versus) {
    return result;
  }
  Outcome personal = outcome;
  if (partner.departure == Departure::Fled) {
    personal = Outcome::Fled;
  } else if (partner.departure == Departure::KnockedOut && outcome != Outcome::Victory) {
    personal = Outcome::Defeat;
  }
  if (world && outcome == Outcome::Victory) {
    result.bits = partnerBits(setup, state, side, rules);
  }
  if (state.wildEvolution) {
    result.wildEvolved = state.wildEvolution->evolved;
  }
  if (partner.departure == Departure::KnockedOut && outcome == Outcome::Victory) {
    result.partnerHp = KnockedOutHp;
    result.care.happiness = KnockedOutHappiness;
    if (world) {
      result.drops = drops(setup, state, rules.rewards, random);
      result.recruitJoined = setup.recruitOnVictory;
    }
    personal = outcome;
  } else {
    switch (personal) {
    case Outcome::Victory:
      result.statGains = statGains(state, side, rules, random);
      if (world) {
        result.drops = drops(setup, state, rules.rewards, random);
      }
      result.injured = injured(side, random);
      {
        const std::int32_t brain = partner.startStats.brain;
        const std::int32_t raised =
            brain + result.statGains.at(static_cast<std::size_t>(StatIndex::Brain));
        result.commandsLearned = commandsLearned(rules.menus, brain, raised);
        result.mpDiscountLearned = mpDiscountLearned(rules.condition.mpDiscounts, brain, raised);
      }
      result.learnedMoves = learnedMoves(side, state, moves, setup.learnChance, random);
      result.care = consequences.victory;
      if (world) {
        result.recruitJoined = setup.recruitOnVictory;
      }
      addPostBattleTiredness(result, partner, rules);
      break;
    case Outcome::Fled:
      result.care = consequences.flee;
      addPostBattleTiredness(result, partner, rules);
      break;
    case Outcome::Defeat:
      result.care = consequences.defeat;
      result.livesLost = consequences.defeatLives;
      // The partner leaves with the HP and MP the fight left it. A lost battle goes on at MAPHEAD
      // section 0x4DE, which calls tamer.c: tamerTickBattleLostLife and then the death map's
      // section 0x48 (dg 212): that script tells a defeat from a sickness by the current HP being
      // 0 and gives the HP and MP back itself (add_stat 6 and 7).
      break;
    }
  }
  result.elapsedMinutes = consequences.elapsedMinutes;
  result.hourCrossed = setup.startMinute + consequences.elapsedMinutes >= MinutesPerHour;
  result.lifetimeHoursLost = result.hourCrossed ? LifetimeHoursPerHour : 0;
  return result;
}

} // namespace

BattleResult settleBattle(Outcome outcome, const BattleSetup& setup, const BattleState& state,
                          const BattleRules& rules, const MoveCatalog& moves,
                          ruleset::Random& random) {
  const PartnerSide side{.fighter = state.partner(),
                         .combatant = setup.partner,
                         .condition = setup.condition,
                         .counters = state.counters};
  return settlePartner(outcome, setup, state, side, true, rules, moves, random);
}

BattleResult settleAlly(Outcome outcome, const BattleSetup& setup, const BattleState& state,
                        const AllyState& ally, const BattleRules& rules, const MoveCatalog& moves,
                        ruleset::Random& random) {
  const Fighter& fighter = state.fighters.at(ally.id);
  const PartnerSide side{.fighter = fighter,
                         .combatant = fighter.combatant,
                         .condition = ally.condition,
                         .counters = ally.counters};
  return settlePartner(outcome, setup, state, side, false, rules, moves, random);
}

} // namespace dwe::game::battle
