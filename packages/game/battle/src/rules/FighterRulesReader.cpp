#include <BattleMessages.hpp>
#include <BattleRules.hpp>
#include <CoreYaml.hpp>
#include <YamlReader.hpp>

#include <cstdint>
#include <string_view>
#include <vector>

#include "rules/value_reader.hpp"

namespace dwe::game::battle {

PartnerAiRules readPartnerAi(ValueReader& in, const YamlNode& node) {
  if (!in.group(node, "partner_ai",
                {"status_target_brain", "switch_margin", "scored_target_brain", "power_weights",
                 "mp_weights", "reach_weights", "even_weight", "empty_slot_weight", "area_brain",
                 "area_min_enemies", "area_weight_per_enemy", "low_hp_percent",
                 "buff_priority_brain_divisor", "buff_priority_base", "buff_priority_decay_frames",
                 "confused_air_percent", "confused_swing_percent", "confused_turn_roll",
                 "confused_turn_from"})) {
    return {};
  }
  PartnerAiRules ai{.statusTargetBrain = in.count(node, "status_target_brain"),
                    .switchMargin = in.any(node, "switch_margin"),
                    .scoredTargetBrain = in.count(node, "scored_target_brain"),
                    .powerWeights = in.numbers<4>(node, "power_weights", false),
                    .mpWeights = in.numbers<4>(node, "mp_weights", false),
                    .reachWeights = in.numbers<4>(node, "reach_weights", false),
                    .evenWeight = in.count(node, "even_weight"),
                    .emptySlotWeight = in.count(node, "empty_slot_weight"),
                    .areaBrain = in.count(node, "area_brain"),
                    .areaMinEnemies = in.count(node, "area_min_enemies"),
                    .areaWeightPerEnemy = in.numbers<3>(node, "area_weight_per_enemy", false),
                    .lowHpPercent = in.percent(node, "low_hp_percent"),
                    .buffPriorityBrainDivisor = in.positive(node, "buff_priority_brain_divisor"),
                    .buffPriorityBase = in.count(node, "buff_priority_base"),
                    .buffPriorityDecayFrames = in.positive(node, "buff_priority_decay_frames"),
                    .confusedAirPercent = in.percent(node, "confused_air_percent"),
                    .confusedSwingPercent = in.percent(node, "confused_swing_percent"),
                    .confusedTurnRoll = in.positive(node, "confused_turn_roll"),
                    .confusedTurnFrom = in.count(node, "confused_turn_from")};
  in.ordered(node, "confused_turn_from", ai.confusedTurnFrom, "confused_turn_roll",
             ai.confusedTurnRoll);
  return ai;
}

EnemyAiRules readEnemyAi(ValueReader& in, const YamlNode& node) {
  if (!in.group(node, "enemy_ai", {"area_weight", "match_cautious_roll"})) {
    return {};
  }
  return {.areaWeight = in.count(node, "area_weight"),
          .matchCautiousRoll = in.positive(node, "match_cautious_roll")};
}

HitRules readHit(ValueReader& in, const YamlNode& node) {
  if (!in.group(node, "hit",
                {"always_hit_below_level", "accuracy_divisor", "attacker_speed_divisor",
                 "speed_scale", "standing_evasion_percent", "block_frames",
                 "blocked_melee_min_percent", "blocked_melee_max_percent", "big_hit_percent"})) {
    return {};
  }
  HitRules hit{.alwaysHitBelowLevel = in.count(node, "always_hit_below_level"),
               .accuracyDivisor = in.positive(node, "accuracy_divisor"),
               .attackerSpeedDivisor = in.positive(node, "attacker_speed_divisor"),
               .speedScale = in.positive(node, "speed_scale"),
               .standingEvasionPercent = in.count(node, "standing_evasion_percent"),
               .blockFrames = in.count(node, "block_frames"),
               .blockedMeleeMinPercent = in.percent(node, "blocked_melee_min_percent"),
               .blockedMeleeMaxPercent = in.percent(node, "blocked_melee_max_percent"),
               .bigHitPercent = in.percent(node, "big_hit_percent")};
  in.ordered(node, "blocked_melee_min_percent", hit.blockedMeleeMinPercent,
             "blocked_melee_max_percent", hit.blockedMeleeMaxPercent);
  return hit;
}

DamageRules readDamage(ValueReader& in, const YamlNode& node) {
  if (!in.group(node, "damage",
                {"affinity_divisor", "difference_cap", "power_scale", "variance_min",
                 "variance_max", "counter_defense_percent", "finisher_charge_divisor",
                 "enemy_finisher_min", "enemy_finisher_max", "min", "max"},
                {"partner_dealt_percent", "partner_taken_percent"})) {
    return {};
  }
  DamageRules damage{.affinityDivisor = in.positive(node, "affinity_divisor"),
                     .differenceCap = in.count(node, "difference_cap"),
                     .powerScale = in.positive(node, "power_scale"),
                     .varianceMin = in.count(node, "variance_min"),
                     .varianceMax = in.count(node, "variance_max"),
                     .counterDefensePercent = in.percent(node, "counter_defense_percent"),
                     .finisherChargeDivisor = in.positive(node, "finisher_charge_divisor"),
                     .enemyFinisherMin = in.count(node, "enemy_finisher_min"),
                     .enemyFinisherMax = in.count(node, "enemy_finisher_max"),
                     .min = in.count(node, "min"),
                     .max = in.positive(node, "max")};
  in.ordered(node, "variance_min", damage.varianceMin, "variance_max", damage.varianceMax);
  in.ordered(node, "enemy_finisher_min", damage.enemyFinisherMin, "enemy_finisher_max",
             damage.enemyFinisherMax);
  in.ordered(node, "min", damage.min, "max", damage.max);
  if (node.find("partner_dealt_percent") != nullptr) {
    damage.partnerDealtPercent = in.count(node, "partner_dealt_percent");
  }
  if (node.find("partner_taken_percent") != nullptr) {
    damage.partnerTakenPercent = in.count(node, "partner_taken_percent");
  }
  return damage;
}

StatusRules readStatus(ValueReader& in, const YamlNode& node) {
  if (!in.group(node, "status",
                {"poison_every_frames", "poison_min_percent", "poison_max_percent",
                 "confusion_min_frames", "confusion_max_frames", "stun_min_frames",
                 "stun_max_frames", "flatten_transition_frames", "flatten_min_frames",
                 "flatten_max_frames"})) {
    return {};
  }
  StatusRules status{.poisonEveryFrames = in.positive(node, "poison_every_frames"),
                     .poisonMinPercent = in.percent(node, "poison_min_percent"),
                     .poisonMaxPercent = in.percent(node, "poison_max_percent"),
                     .confusionMinFrames = in.positive(node, "confusion_min_frames"),
                     .confusionMaxFrames = in.positive(node, "confusion_max_frames"),
                     .stunMinFrames = in.positive(node, "stun_min_frames"),
                     .stunMaxFrames = in.positive(node, "stun_max_frames"),
                     .flattenTransitionFrames = in.positive(node, "flatten_transition_frames"),
                     .flattenMinFrames = in.positive(node, "flatten_min_frames"),
                     .flattenMaxFrames = in.positive(node, "flatten_max_frames")};
  in.ordered(node, "poison_min_percent", status.poisonMinPercent, "poison_max_percent",
             status.poisonMaxPercent);
  in.ordered(node, "confusion_min_frames", status.confusionMinFrames, "confusion_max_frames",
             status.confusionMaxFrames);
  in.ordered(node, "stun_min_frames", status.stunMinFrames, "stun_max_frames",
             status.stunMaxFrames);
  in.ordered(node, "flatten_transition_frames", status.flattenTransitionFrames,
             "flatten_min_frames", status.flattenMinFrames);
  in.ordered(node, "flatten_min_frames", status.flattenMinFrames, "flatten_max_frames",
             status.flattenMaxFrames);
  return status;
}

FinisherRules readFinisher(ValueReader& in, const YamlNode& node) {
  if (!in.group(node, "finisher",
                {"goal_base", "per_frame", "per_attack", "per_block", "per_blocked_attack",
                 "progress_divisor", "aura_frames", "charge_per_press", "charge_cap"})) {
    return {};
  }
  return {.goalBase = in.positive(node, "goal_base"),
          .perFrame = in.count(node, "per_frame"),
          .perAttack = in.count(node, "per_attack"),
          .perBlock = in.count(node, "per_block"),
          .perBlockedAttack = in.count(node, "per_blocked_attack"),
          .progressDivisor = in.positive(node, "progress_divisor"),
          .auraFrames = in.count(node, "aura_frames"),
          .chargePerPress = in.count(node, "charge_per_press"),
          .chargeCap = in.count(node, "charge_cap")};
}

} // namespace dwe::game::battle
