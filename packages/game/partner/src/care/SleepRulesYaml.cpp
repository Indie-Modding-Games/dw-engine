#include "care/SleepRulesYaml.hpp"

#include <PartnerMessages.hpp>

#include <string>
#include <string_view>
#include <vector>

#include "section_reading.hpp"

namespace dwe::game::partner {

namespace {

using assets::YamlReader;
using core::YamlNode;
using messages::formatMessage;
using namespace reading;

constexpr std::string_view TirednessPerMinuteKey = "tiredness_percent_per_minute";
constexpr std::string_view TirednessThresholdKey = "tiredness_threshold";
constexpr std::string_view AwakeCutMinutesKey = "awake_cut_minutes";
constexpr std::string_view BabyAwakeKey = "baby_awake_hours";
constexpr std::string_view InTrainingAwakeKey = "in_training_awake_hours";
constexpr std::string_view YoungVariationKey = "young_awake_variation_hours";
constexpr std::string_view PatternsKey = "patterns";
constexpr std::string_view BabyPenaltyKey = "baby_sleepy_penalty";
constexpr std::string_view InTrainingPenaltyKey = "in_training_sleepy_penalty";
constexpr std::string_view AdultPenaltyKey = "adult_sleepy_penalty";
constexpr std::string_view MissedSleepTamerKey = "missed_sleep_tamer_level_percent";
constexpr std::string_view RegenerationKey = "regeneration";
constexpr std::string_view SickPenaltyKey = "sick_penalty";
constexpr std::string_view InjuredPenaltyKey = "injured_penalty";
constexpr std::string_view HungryWeightLossKey = "hungry_weight_loss";
constexpr std::string_view FadeKey = "fade";
constexpr std::string_view FadeOutKey = "out_frames";
constexpr std::string_view FadeInKey = "in_frames";
constexpr std::string_view ControlFrameKey = "control_frame";
constexpr std::string_view SceneKey = "scene";
constexpr std::string_view PlayerClipKey = "player_clip";
constexpr std::string_view PartnerIdleClipKey = "partner_idle_clip";
constexpr std::string_view PartnerYawnClipKey = "partner_yawn_clip";
constexpr std::string_view PartnerLieDownClipKey = "partner_lie_down_clip";
constexpr std::string_view FadeLeadFramesKey = "fade_lead_frames";
constexpr std::string_view SleepyHourKey = "sleepy_hour";
constexpr std::string_view SleepyMinuteKey = "sleepy_minute";
constexpr std::string_view WakeHourKey = "wake_hour";
constexpr std::string_view WakeMinuteKey = "wake_minute";
constexpr std::string_view AwakeHoursKey = "awake_hours";
constexpr std::string_view AsleepHoursKey = "asleep_hours";
constexpr std::string_view EveryFramesKey = "every_frames";
constexpr std::string_view HpMpPercentKey = "hp_mp_percent";
constexpr std::string_view HpMpRangeKey = "hp_mp_percent_range";
constexpr std::string_view TirednessPercentKey = "tiredness_percent";
constexpr std::string_view TirednessRangeKey = "tiredness_percent_range";
constexpr std::string_view WeightDivisorKey = "weight_divisor";
constexpr std::string_view PillowKey = "pillow_percent";
constexpr std::string_view LikedAreaPercentKey = "liked_area_percent";
constexpr std::string_view DislikedAreaPercentKey = "disliked_area_percent";

SleepPattern readPattern(YamlReader& reader, const YamlNode& node) {
  if (!reader.expectKeys(node, messages::SleepPatternText,
                         {SleepyHourKey, SleepyMinuteKey, WakeHourKey, WakeMinuteKey, AwakeHoursKey,
                          AsleepHoursKey})) {
    return {};
  }
  return {.sleepyHour = nonNegative(reader, node, SleepyHourKey),
          .sleepyMinute = nonNegative(reader, node, SleepyMinuteKey),
          .wakeHour = nonNegative(reader, node, WakeHourKey),
          .wakeMinute = nonNegative(reader, node, WakeMinuteKey),
          .awakeHours = positive(reader, node, AwakeHoursKey),
          .asleepHours = positive(reader, node, AsleepHoursKey)};
}

SleepyPenalty readPenalty(YamlReader& reader, const YamlNode& parent, std::string_view key) {
  const YamlNode* node = nullptr;
  if (!group(reader, parent, key, {EveryFramesKey, HappinessKey, DisciplineKey}, node)) {
    return {};
  }
  return {.everyFrames = positive(reader, *node, EveryFramesKey),
          .happiness = integer(reader, *node, HappinessKey),
          .discipline = integer(reader, *node, DisciplineKey)};
}

SleepRegeneration readRegeneration(YamlReader& reader, const YamlNode& parent) {
  const YamlNode* node = nullptr;
  if (!group(reader, parent, RegenerationKey,
             {HpMpPercentKey, HpMpRangeKey, TirednessPercentKey, TirednessRangeKey,
              WeightDivisorKey, PillowKey, LikedAreaPercentKey, DislikedAreaPercentKey},
             node)) {
    return {};
  }
  return {.hpMpPercent = nonNegative(reader, *node, HpMpPercentKey),
          .hpMpPercentRange = nonNegative(reader, *node, HpMpRangeKey),
          .tirednessPercent = nonNegative(reader, *node, TirednessPercentKey),
          .tirednessPercentRange = nonNegative(reader, *node, TirednessRangeKey),
          .weightDivisor = positive(reader, *node, WeightDivisorKey),
          .pillowPercent = nonNegative(reader, *node, PillowKey),
          .likedAreaPercent = nonNegative(reader, *node, LikedAreaPercentKey),
          .dislikedAreaPercent = nonNegative(reader, *node, DislikedAreaPercentKey)};
}

SleepFade readFade(YamlReader& reader, const YamlNode& parent) {
  const YamlNode* node = nullptr;
  if (!group(reader, parent, FadeKey, {FadeOutKey, FadeInKey, ControlFrameKey}, node)) {
    return {};
  }
  const SleepFade fade{.outFrames = positive(reader, *node, FadeOutKey),
                       .inFrames = positive(reader, *node, FadeInKey),
                       .controlFrame = positive(reader, *node, ControlFrameKey)};
  if (reader.ok() && fade.controlFrame > fade.inFrames) {
    reader.fail(*node, formatMessage(messages::MinAboveMax, ControlFrameKey, FadeInKey));
  }
  return fade;
}

SleepScene readScene(YamlReader& reader, const YamlNode& parent) {
  const YamlNode* node = nullptr;
  if (!group(reader, parent, SceneKey,
             {PlayerClipKey, PartnerIdleClipKey, PartnerYawnClipKey, PartnerLieDownClipKey,
              FadeLeadFramesKey},
             node)) {
    return {};
  }
  return {.playerClip = nonNegative(reader, *node, PlayerClipKey),
          .partnerIdleClip = nonNegative(reader, *node, PartnerIdleClipKey),
          .partnerYawnClip = nonNegative(reader, *node, PartnerYawnClipKey),
          .partnerLieDownClip = nonNegative(reader, *node, PartnerLieDownClipKey),
          .fadeLeadFrames = nonNegative(reader, *node, FadeLeadFramesKey)};
}

} // namespace

SleepRules readSleepRules(YamlReader& reader, const YamlNode& root) {
  const YamlNode* node = nullptr;
  if (!group(reader, root, SleepRulesKey,
             {TirednessPerMinuteKey, TirednessThresholdKey, AwakeCutMinutesKey, BabyAwakeKey,
              InTrainingAwakeKey, YoungVariationKey, PatternsKey, BabyPenaltyKey,
              InTrainingPenaltyKey, AdultPenaltyKey, MissedSleepTamerKey, RegenerationKey,
              SickPenaltyKey, InjuredPenaltyKey, HungryWeightLossKey, FadeKey, SceneKey},
             node)) {
    return {};
  }
  SleepRules rules;
  rules.tirednessPercentPerMinute = nonNegative(reader, *node, TirednessPerMinuteKey);
  rules.tirednessThreshold = positive(reader, *node, TirednessThresholdKey);
  rules.awakeCutMinutes = positive(reader, *node, AwakeCutMinutesKey);
  rules.babyAwakeHours = nonNegative(reader, *node, BabyAwakeKey);
  rules.inTrainingAwakeHours = nonNegative(reader, *node, InTrainingAwakeKey);
  rules.youngAwakeVariationHours = nonNegative(reader, *node, YoungVariationKey);
  const YamlNode& patterns = reader.field(*node, PatternsKey);
  if (reader.ok()) {
    for (const YamlNode& pattern : reader.sequence(patterns, PatternsKey)) {
      rules.patterns.push_back(readPattern(reader, pattern));
    }
    if (reader.ok() && rules.patterns.empty()) {
      reader.fail(patterns, formatMessage(messages::NoneListed, PatternsKey));
    }
  }
  rules.babySleepyPenalty = readPenalty(reader, *node, BabyPenaltyKey);
  rules.inTrainingSleepyPenalty = readPenalty(reader, *node, InTrainingPenaltyKey);
  rules.adultSleepyPenalty = readPenalty(reader, *node, AdultPenaltyKey);
  rules.missedSleepTamerLevelPercent = nonNegative(reader, *node, MissedSleepTamerKey);
  rules.regeneration = readRegeneration(reader, *node);
  rules.sickPenalty = moodChange(reader, *node, SickPenaltyKey);
  rules.injuredPenalty = moodChange(reader, *node, InjuredPenaltyKey);
  rules.hungryWeightLoss = nonNegative(reader, *node, HungryWeightLossKey);
  rules.fade = readFade(reader, *node);
  rules.scene = readScene(reader, *node);
  return rules;
}

} // namespace dwe::game::partner
