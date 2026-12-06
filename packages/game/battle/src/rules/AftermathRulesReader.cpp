#include <BattleMessages.hpp>
#include <BattleRules.hpp>
#include <CoreYaml.hpp>
#include <YamlReader.hpp>

#include <cstdint>
#include <string_view>
#include <vector>

#include "rules/value_reader.hpp"

namespace dwe::game::battle {

namespace {

CareChange readCareChange(ValueReader& in, const YamlNode& node, std::string_view what) {
  if (!in.group(node, what, {"happiness", "discipline", "tiredness", "battles"})) {
    return {};
  }
  return {.happiness = in.any(node, "happiness"),
          .discipline = in.any(node, "discipline"),
          .tiredness = in.any(node, "tiredness"),
          .battles = in.count(node, "battles")};
}

StatGainFallback readFallback(ValueReader& in, const YamlNode& node) {
  if (!in.group(node, "fallback",
                {"hp_lost_percent", "attacks", "big_hits", "blocks", "speed_hp_lost_percent",
                 "brain_attacks", "brain_big_hits"})) {
    return {};
  }
  return {.hpLostPercent = in.percent(node, "hp_lost_percent"),
          .attacks = in.count(node, "attacks"),
          .bigHits = in.count(node, "big_hits"),
          .blocks = in.count(node, "blocks"),
          .speedHpLostPercent = in.percent(node, "speed_hp_lost_percent"),
          .brainAttacks = in.count(node, "brain_attacks"),
          .brainBigHits = in.count(node, "brain_big_hits")};
}

} // namespace

ConditionRules readCondition(ValueReader& in, const YamlNode& node) {
  ConditionRules condition;
  if (!in.group(node, "condition",
                {"stat_penalty_percent", "mp_cost_extra_percent", "mp_discounts"})) {
    return condition;
  }
  condition.statPenaltyPercent = in.percent(node, "stat_penalty_percent");
  condition.mpCostExtraPercent = in.count(node, "mp_cost_extra_percent");
  for (const YamlNode& item : in.yaml().sequence(in.field(node, "mp_discounts"), "mp_discounts")) {
    if (!in.group(item, "an MP discount", {"brain", "percent"})) {
      break;
    }
    const MpDiscount discount{.brain = in.count(item, "brain"),
                              .percent = in.percent(item, "percent")};
    if (in.yaml().ok() && !condition.mpDiscounts.empty() &&
        condition.mpDiscounts.back().brain <= discount.brain) {
      in.yaml().fail(item, messages::DiscountsNotSorted);
    }
    condition.mpDiscounts.push_back(discount);
  }
  return condition;
}

EndingRules readEnding(ValueReader& in, const YamlNode& node) {
  if (!in.group(node, "ending",
                {"flee_frames", "flee_ignores_hits_from", "revive_frames",
                 "revive_countdown_shown_at", "flee_fade_from", "flee_fade_frames", "flee_way_out",
                 "stalemate_seconds"})) {
    return {};
  }
  EndingRules ending{.fleeFrames = in.positive(node, "flee_frames"),
                     .fleeIgnoresHitsFrom = in.count(node, "flee_ignores_hits_from"),
                     .reviveFrames = in.positive(node, "revive_frames"),
                     .reviveCountdownShownAt = in.count(node, "revive_countdown_shown_at"),
                     .fleeFadeFrom = in.count(node, "flee_fade_from"),
                     .fleeFadeFrames = in.positive(node, "flee_fade_frames"),
                     .fleeWayOut = in.count(node, "flee_way_out"),
                     .stalemateSeconds = in.positive(node, "stalemate_seconds")};
  in.ordered(node, "flee_fade_from", ending.fleeFadeFrom, "flee_frames", ending.fleeFrames);
  in.ordered(node, "flee_ignores_hits_from", ending.fleeIgnoresHitsFrom, "flee_frames",
             ending.fleeFrames);
  in.ordered(node, "revive_countdown_shown_at", ending.reviveCountdownShownAt, "revive_frames",
             ending.reviveFrames);
  return ending;
}

ConsequenceRules readConsequences(ValueReader& in, const YamlNode& node) {
  if (!in.group(node, "consequences",
                {"victory", "flee", "defeat", "after_battle_tiredness", "after_battle_food",
                 "mp_tiredness_below_percent", "mp_tiredness_scale", "defeat_lives",
                 "elapsed_minutes"})) {
    return {};
  }
  return {.victory = readCareChange(in, in.field(node, "victory"), "victory"),
          .flee = readCareChange(in, in.field(node, "flee"), "flee"),
          .defeat = readCareChange(in, in.field(node, "defeat"), "defeat"),
          .afterBattleTiredness = in.any(node, "after_battle_tiredness"),
          .afterBattleFood = in.any(node, "after_battle_food"),
          .mpTirednessBelowPercent = in.percent(node, "mp_tiredness_below_percent"),
          .mpTirednessScale = in.count(node, "mp_tiredness_scale"),
          .defeatLives = in.count(node, "defeat_lives"),
          .elapsedMinutes = in.count(node, "elapsed_minutes")};
}

RewardRules readRewards(ValueReader& in, const YamlNode& node) {
  RewardRules rewards;
  if (!in.group(node, "rewards",
                {"enemy_factors", "partner_scale", "fallback", "no_drop_maps", "tracked_moves"})) {
    return rewards;
  }
  for (const YamlNode& item :
       in.yaml().sequence(in.field(node, "enemy_factors"), "enemy_factors")) {
    rewards.enemyFactors.push_back(in.yaml().integer<std::int32_t>(item));
  }
  rewards.partnerScale = in.positive(node, "partner_scale");
  rewards.fallback = readFallback(in, in.field(node, "fallback"));
  for (const YamlNode& item : in.yaml().sequence(in.field(node, "no_drop_maps"), "no_drop_maps")) {
    rewards.noDropMaps.push_back(in.yaml().text(item));
  }
  rewards.trackedMoves = in.count(node, "tracked_moves");
  return rewards;
}

} // namespace dwe::game::battle
