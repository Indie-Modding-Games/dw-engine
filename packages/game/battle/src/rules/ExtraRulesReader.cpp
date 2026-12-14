#include <BattleMessages.hpp>
#include <BattleRules.hpp>
#include <CoreYaml.hpp>
#include <Specialties.hpp>
#include <YamlReader.hpp>

#include <string>
#include <utility>

#include "rules/value_reader.hpp"

namespace dwe::game::battle {

namespace {

CriticalRules readCritical(ValueReader& in, const YamlNode& node) {
  if (!in.group(node, "critical", {"chance_percent", "damage_percent"}, {"finishers", "burst"})) {
    return {};
  }
  CriticalRules critical{.on = true,
                         .chancePercent = in.percent(node, "chance_percent"),
                         .damagePercent = in.positive(node, "damage_percent"),
                         .finishers = false,
                         .burst = {}};
  if (const YamlNode* finishers = node.find("finishers")) {
    critical.finishers = in.yaml().boolean(*finishers);
  }
  if (const YamlNode* burst = node.find("burst")) {
    for (const YamlNode& kind : in.yaml().sequence(*burst, "burst")) {
      critical.burst.push_back(in.yaml().integer<std::int32_t>(kind));
    }
  }
  return critical;
}

WinStatGainRules readWinStatGain(ValueReader& in, const YamlNode& node) {
  if (!in.group(node, "win_stat_gain", {"divisor"}, {"at_least"})) {
    return {};
  }
  return {.on = true,
          .divisor = in.positive(node, "divisor"),
          .atLeast = node.find("at_least") != nullptr ? in.count(node, "at_least") : 0};
}

WonBitsRules readWonBits(ValueReader& in, const YamlNode& node) {
  if (!in.group(node, "won_bits", {"percent"}, {})) {
    return {};
  }
  return {.percent = in.count(node, "percent")};
}

StatScalingRules readStatScaling(ValueReader& in, const YamlNode& node) {
  if (!in.group(node, "stat_scaling", {}, {"stat_cap", "offense_tail", "defense_curve"})) {
    return {};
  }
  StatScalingRules scaling;
  if (node.find("stat_cap") != nullptr) {
    scaling.statCap = in.positive(node, "stat_cap");
  }
  if (const YamlNode* tail = node.find("offense_tail");
      tail != nullptr && in.group(*tail, "offense_tail", {"half", "divisor"})) {
    scaling.offenseTailHalf = in.positive(*tail, "half");
    scaling.offenseTailDivisor = in.positive(*tail, "divisor");
  }
  if (const YamlNode* curve = node.find("defense_curve");
      curve != nullptr && in.group(*curve, "defense_curve", {"knee", "scale"})) {
    scaling.defenseKnee = in.positive(*curve, "knee");
    scaling.defenseScale = in.positive(*curve, "scale");
  }
  return scaling;
}

EnemyVarietyRules readEnemyVariety(ValueReader& in, const YamlNode& node) {
  if (!in.group(node, "enemy_variety", {},
                {"weak_power_below", "repeat_percent", "empty_slot_percent", "empty_slot_min"})) {
    return {};
  }
  const auto optional = [&](std::string_view key, std::int32_t fallback) {
    return node.find(key) != nullptr ? in.count(node, key) : fallback;
  };
  return {.on = true,
          .weakPowerBelow = optional("weak_power_below", 0),
          .repeatPercent = optional("repeat_percent", 100),
          .emptySlotPercent = optional("empty_slot_percent", 100),
          .emptySlotMin = optional("empty_slot_min", 0)};
}

WildEvolutionTarget readWildTarget(ValueReader& in, const YamlNode& node) {
  if (node.isScalar()) {
    return {.species = in.yaml().text(node), .moves = {}};
  }
  if (!in.group(node, "targets", {"into"}, {"moves"})) {
    return {};
  }
  WildEvolutionTarget target{.species = in.text(node, "into"), .moves = {}};
  if (const YamlNode* moves = node.find("moves")) {
    for (const YamlNode& move : in.yaml().sequence(*moves, "moves")) {
      target.moves.push_back(in.yaml().text(move));
    }
  }
  return target;
}

std::map<std::int32_t, std::int32_t> readLevelPercents(ValueReader& in, const YamlNode& node) {
  std::map<std::int32_t, std::int32_t> percents;
  for (const auto& [level, percent] :
       in.numberedValues(node, messages::NotLevelKey, "stat_percent")) {
    percents[level] = percent;
  }
  return percents;
}

WildEvolutionRules readWildEvolution(ValueReader& in, const YamlNode& node) {
  if (!in.group(node, "wild_evolution", {"targets"},
                {"roll", "eligible", "stat_percent", "hp_percent", "bits_percent", "low_hp",
                 "wait_frames", "freeze_frames", "change_frame"})) {
    return {};
  }
  WildEvolutionRules rules;
  rules.on = true;
  const YamlNode& targets = in.field(node, "targets");
  if (!targets.isMapping()) {
    in.yaml().fail(targets, messages::formatMessage(messages::NotSpeciesMap, "targets"));
    return {};
  }
  for (const core::YamlEntry& entry : targets.entries()) {
    rules.targets.emplace(std::string{entry.key}, readWildTarget(in, entry.value));
  }
  const auto optional = [&](const YamlNode& from, std::string_view key, std::int32_t& value) {
    if (from.find(key) != nullptr) {
      value = in.count(from, key);
    }
  };
  if (const YamlNode* roll = node.find("roll");
      roll != nullptr &&
      in.group(*roll, "roll", {}, {"hp_percent", "chance", "chance_far", "far_stages"})) {
    optional(*roll, "hp_percent", rules.rollHpPercent);
    optional(*roll, "chance", rules.chance);
    optional(*roll, "chance_far", rules.chanceFar);
    optional(*roll, "far_stages", rules.farStages);
  }
  if (const YamlNode* eligible = node.find("eligible");
      eligible != nullptr &&
      in.group(*eligible, "eligible", {}, {"strength_percent", "partner_hp_percent"})) {
    optional(*eligible, "strength_percent", rules.strengthPercent);
    optional(*eligible, "partner_hp_percent", rules.partnerHpPercent);
  }
  if (const YamlNode* low = node.find("low_hp");
      low != nullptr && in.group(*low, "low_hp", {}, {"chance", "threshold"})) {
    optional(*low, "chance", rules.lowHpChance);
    optional(*low, "threshold", rules.lowHpThreshold);
  }
  if (const YamlNode* percents = node.find("stat_percent")) {
    rules.statPercent = readLevelPercents(in, *percents);
  }
  optional(node, "hp_percent", rules.hpPercent);
  optional(node, "bits_percent", rules.bitsPercent);
  optional(node, "wait_frames", rules.waitFrames);
  optional(node, "freeze_frames", rules.freezeFrames);
  optional(node, "change_frame", rules.changeFrame);
  in.ordered(node, "change_frame", rules.changeFrame, "freeze_frames", rules.freezeFrames);
  return rules;
}

core::Result<void> addSpecialties(BattleRules& rules, const ruleset::Ruleset& ruleset) {
  auto specialties = ruleset::readSpecialtyRules(ruleset, SpecialCount);
  if (!specialties) {
    return std::unexpected{specialties.error()};
  }
  if (specialties->empty()) {
    return {};
  }
  auto chart = ruleset::specialtyChart(rules.affinity.factors, *specialties);
  if (!chart) {
    return std::unexpected{chart.error()};
  }
  rules.affinity.factors = std::move(*chart);
  rules.affinity.added = std::move(specialties->added);
  return {};
}

} // namespace

core::Result<BattleExtraRules> readBattleExtraRules(const ruleset::Section& section) {
  assets::YamlReader reader;
  ValueReader in{reader};
  const YamlNode& root = section.node;
  if (!in.group(root, ExtrasSectionName, {},
                {"critical", "win_stat_gain", "won_bits", "stat_scaling", "enemy_variety",
                 "wild_evolution"})) {
    return std::unexpected{reader.error(section.file)};
  }
  BattleExtraRules extras;
  if (const YamlNode* node = root.find("critical")) {
    extras.critical = readCritical(in, *node);
  }
  if (const YamlNode* node = root.find("win_stat_gain")) {
    extras.winStatGain = readWinStatGain(in, *node);
  }
  if (const YamlNode* node = root.find("won_bits")) {
    extras.wonBits = readWonBits(in, *node);
  }
  if (const YamlNode* node = root.find("stat_scaling")) {
    extras.statScaling = readStatScaling(in, *node);
  }
  if (const YamlNode* node = root.find("enemy_variety")) {
    extras.enemyVariety = readEnemyVariety(in, *node);
  }
  if (const YamlNode* node = root.find("wild_evolution")) {
    extras.wildEvolution = readWildEvolution(in, *node);
  }
  return reader.finish(std::move(extras), section.file);
}

core::Result<void> checkBattleExtrasSection(const ruleset::Section& section) {
  auto extras = readBattleExtraRules(section);
  if (!extras) {
    return std::unexpected{extras.error()};
  }
  return {};
}

core::Result<void> applyRulesetAdditions(BattleRules& rules, const ruleset::Ruleset& ruleset) {
  if (auto added = addSpecialties(rules, ruleset); !added) {
    return added;
  }
  if (const ruleset::Section* section = ruleset.section(ExtrasSectionName)) {
    auto extras = readBattleExtraRules(*section);
    if (!extras) {
      return std::unexpected{extras.error()};
    }
    rules.extras = std::move(*extras);
    if (rules.extras.statScaling.statCap > 0) {
      rules.limits.statCap = rules.extras.statScaling.statCap;
    }
  }
  return {};
}

std::int32_t sparkKindOf(const AffinityRules& affinity, std::int32_t special) {
  if (special >= 0 && std::cmp_less(special, SpecialCount)) {
    return special;
  }
  const ruleset::AddedSpecialty* added = addedSpecialtyOf(affinity, special);
  return added != nullptr && added->spark ? *added->spark : special;
}

const ruleset::AddedSpecialty* addedSpecialtyOf(const AffinityRules& affinity,
                                                std::int32_t special) {
  if (special < static_cast<std::int32_t>(SpecialCount)) {
    return nullptr;
  }
  const auto index = static_cast<std::size_t>(special) - SpecialCount;
  return index < affinity.added.size() ? &affinity.added[index] : nullptr;
}

} // namespace dwe::game::battle
