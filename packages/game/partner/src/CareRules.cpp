#include <CareRules.hpp>
#include <PartnerMessages.hpp>

#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "care/SleepRulesYaml.hpp"
#include "care/ToiletRulesYaml.hpp"
#include "section_reading.hpp"

namespace dwe::game::partner {

namespace {

using assets::YamlReader;
using core::YamlNode;
using messages::formatMessage;
using namespace reading;

// The groups of the care section.
constexpr std::string_view LimitsKey = "limits";
constexpr std::string_view StartKey = "start";
constexpr std::string_view HungerRulesKey = "hunger";
constexpr std::string_view RefusalKey = "refusal";
constexpr std::string_view SicknessKey = "sickness";
constexpr std::string_view MoodRulesKey = "mood";
constexpr std::string_view TirednessGroupKey = "tiredness";
constexpr std::string_view YearKey = "year";
constexpr std::string_view StrategiesKey = "strategies";

// limits
constexpr std::string_view HappinessMinKey = "happiness_min";
constexpr std::string_view HappinessMaxKey = "happiness_max";
constexpr std::string_view DisciplineMaxKey = "discipline_max";
constexpr std::string_view TirednessMaxKey = "tiredness_max";
constexpr std::string_view WeightMinKey = "weight_min";
constexpr std::string_view WeightMaxKey = "weight_max";
constexpr std::string_view HpMpMaxKey = "hp_mp_max";
constexpr std::string_view StatMaxKey = "stat_max";
constexpr std::string_view StatMinKey = "stat_min";
constexpr std::string_view StatGainMaxKey = "stat_gain_max";

// hunger
constexpr std::string_view BabyIntervalKey = "baby_interval_hours";
constexpr std::string_view InTrainingIntervalKey = "in_training_interval_hours";
constexpr std::string_view WindowMinutesKey = "window_minutes";
constexpr std::string_view WindowStepFramesKey = "window_step_frames";
constexpr std::string_view StarvingWeightLossKey = "starving_weight_loss_minutes";
constexpr std::string_view TiredHungerTirednessKey = "tired_hunger_tiredness";
constexpr std::string_view TiredHungerFramesKey = "tired_hunger_frames";
constexpr std::string_view TiredHungerMinutesKey = "tired_hunger_minutes";
constexpr std::string_view FedHappinessKey = "fed_happiness";
constexpr std::string_view FedDisciplineKey = "fed_discipline";
constexpr std::string_view OverfedHappinessKey = "overfed_happiness";
constexpr std::string_view OverfedDisciplineKey = "overfed_discipline";
constexpr std::string_view FavoriteEnergyKey = "favorite_energy_percent";
constexpr std::string_view FavoriteHappinessKey = "favorite_happiness";
constexpr std::string_view FavoriteSicknessKey = "favorite_sickness_percent";
constexpr std::string_view FavoriteHpMpGainKey = "favorite_hp_mp_gain";
constexpr std::string_view FavoriteStatGainKey = "favorite_stat_gain";

// refusal
constexpr std::string_view DisciplineBaseKey = "discipline_base";
constexpr std::string_view DisciplineBonusMinKey = "discipline_bonus_min";
constexpr std::string_view DisciplineBonusRangeKey = "discipline_bonus_range";
constexpr std::string_view FavoriteRefusalKey = "favorite_refusal_percent";

// sickness
constexpr std::string_view MissedSleepHoursKey = "missed_sleep_hours";
constexpr std::string_view TriesOffsetKey = "tries_offset";
constexpr std::string_view TriesPercentKey = "tries_percent";
constexpr std::string_view TirednessOffsetKey = "tiredness_offset";
constexpr std::string_view DislikedAreaHoursKey = "disliked_area_hours";
constexpr std::string_view InjuryHoursKey = "injury_hours";
constexpr std::string_view UntreatedHoursKey = "untreated_hours";
constexpr std::string_view OnSickHappinessKey = "on_sick_happiness";
constexpr std::string_view HourlyPenaltyKey = "hourly_penalty";

// mood
constexpr std::string_view ScoldDisciplineKey = "scold_discipline";
constexpr std::string_view ScoldHappinessKey = "scold_happiness";
constexpr std::string_view BoostedScoldDisciplineKey = "boosted_scold_discipline";
constexpr std::string_view BoostedScoldHappinessKey = "boosted_scold_happiness";
constexpr std::string_view PraiseDisciplineKey = "praise_discipline";
constexpr std::string_view PraiseHappinessKey = "praise_happiness";
constexpr std::string_view PraiseDivisorKey = "praise_discipline_divisor";
constexpr std::string_view SulkCheckKey = "sulk_check_frames";
constexpr std::string_view SulkRecoveryKey = "sulk_recovery_frames";
constexpr std::string_view SulkStatLossFramesKey = "sulk_stat_loss_frames";
constexpr std::string_view SulkStatLossPercentKey = "sulk_stat_loss_percent";
constexpr std::string_view AreaEffectFramesKey = "area_effect_frames";
constexpr std::string_view LikedAreaKey = "liked_area";
constexpr std::string_view DislikedAreaKey = "disliked_area";
constexpr std::string_view AreaTimerLimitKey = "area_timer_limit_frames";

// tiredness
constexpr std::string_view TiredThresholdKey = "tired_threshold";
constexpr std::string_view TiredHappinessKey = "tired_happiness";
constexpr std::string_view TiredHappinessFramesKey = "tired_happiness_frames";
constexpr std::string_view SubTirednessThresholdKey = "sub_tiredness_threshold";

// year
constexpr std::string_view HappyHappinessKey = "happy_happiness";
constexpr std::string_view HappyTamerKey = "happy_tamer_level_percent";
constexpr std::string_view UnhappyTamerKey = "unhappy_tamer_level_percent";

// strategies
constexpr std::string_view CareMistakesKey = "care_mistakes";
constexpr std::string_view SicknessRollKey = "sickness_roll";
constexpr std::string_view ItemRefusalKey = "item_refusal";

// quirks
constexpr std::string_view ToiletDoublesPoopInterval = "toilet_doubles_poop_interval";

CareLimits readLimits(YamlReader& reader, const YamlNode& root) {
  const YamlNode* node = nullptr;
  if (!group(reader, root, LimitsKey,
             {HappinessMinKey, HappinessMaxKey, DisciplineMaxKey, TirednessMaxKey, WeightMinKey,
              WeightMaxKey, HpMpMaxKey, StatMaxKey, StatMinKey, StatGainMaxKey},
             node)) {
    return {};
  }
  CareLimits limits{.happinessMin = integer(reader, *node, HappinessMinKey),
                    .happinessMax = integer(reader, *node, HappinessMaxKey),
                    .disciplineMax = positive(reader, *node, DisciplineMaxKey),
                    .tirednessMax = positive(reader, *node, TirednessMaxKey),
                    .weightMin = positive(reader, *node, WeightMinKey),
                    .weightMax = positive(reader, *node, WeightMaxKey),
                    .hpMpMax = positive(reader, *node, HpMpMaxKey),
                    .statMax = positive(reader, *node, StatMaxKey),
                    .statMin = positive(reader, *node, StatMinKey),
                    .statGainMax = positive(reader, *node, StatGainMaxKey)};
  if (reader.ok() && limits.happinessMin > limits.happinessMax) {
    reader.fail(*node, formatMessage(messages::MinAboveMax, HappinessMinKey, HappinessMaxKey));
  }
  if (reader.ok() && limits.weightMin > limits.weightMax) {
    reader.fail(*node, formatMessage(messages::MinAboveMax, WeightMinKey, WeightMaxKey));
  }
  if (reader.ok() && limits.statMin > limits.statMax) {
    reader.fail(*node, formatMessage(messages::MinAboveMax, StatMinKey, StatMaxKey));
  }
  return limits;
}

CareStart readStart(YamlReader& reader, const YamlNode& root) {
  const YamlNode* node = nullptr;
  if (!group(reader, root, StartKey, {DisciplineKey, HappinessKey}, node)) {
    return {};
  }
  return {.discipline = integer(reader, *node, DisciplineKey),
          .happiness = integer(reader, *node, HappinessKey)};
}

HungerRules readHungerRules(YamlReader& reader, const YamlNode& root) {
  const YamlNode* node = nullptr;
  if (!group(reader, root, HungerRulesKey,
             {BabyIntervalKey, InTrainingIntervalKey, WindowMinutesKey, WindowStepFramesKey,
              StarvingWeightLossKey, TiredHungerTirednessKey, TiredHungerFramesKey,
              TiredHungerMinutesKey, FedHappinessKey, FedDisciplineKey, OverfedHappinessKey,
              OverfedDisciplineKey, FavoriteEnergyKey, FavoriteHappinessKey, FavoriteSicknessKey,
              FavoriteHpMpGainKey, FavoriteStatGainKey},
             node)) {
    return {};
  }
  StatBlock gain;
  const std::int32_t hpMpGain = nonNegative(reader, *node, FavoriteHpMpGainKey);
  const std::int32_t statGain = nonNegative(reader, *node, FavoriteStatGainKey);
  for (const Stat stat : AllStats) {
    gain[stat] = stat == Stat::Hp || stat == Stat::Mp ? hpMpGain : statGain;
  }
  return {.babyIntervalHours = positive(reader, *node, BabyIntervalKey),
          .inTrainingIntervalHours = positive(reader, *node, InTrainingIntervalKey),
          .windowMinutes = positive(reader, *node, WindowMinutesKey),
          .windowStepFrames = positive(reader, *node, WindowStepFramesKey),
          .starvingWeightLossMinutes = positive(reader, *node, StarvingWeightLossKey),
          .tiredHungerTiredness = nonNegative(reader, *node, TiredHungerTirednessKey),
          .tiredHungerFrames = nonNegative(reader, *node, TiredHungerFramesKey),
          .tiredHungerMinutes = nonNegative(reader, *node, TiredHungerMinutesKey),
          .fed = {.happiness = integer(reader, *node, FedHappinessKey),
                  .discipline = integer(reader, *node, FedDisciplineKey)},
          .overfed = {.happiness = integer(reader, *node, OverfedHappinessKey),
                      .discipline = integer(reader, *node, OverfedDisciplineKey)},
          .favoriteEnergyPercent = nonNegative(reader, *node, FavoriteEnergyKey),
          .favoriteHappiness = integer(reader, *node, FavoriteHappinessKey),
          .favoriteSicknessPercent = nonNegative(reader, *node, FavoriteSicknessKey),
          .favoriteGain = gain};
}

RefusalRules readRefusal(YamlReader& reader, const YamlNode& root) {
  const YamlNode* node = nullptr;
  if (!group(
          reader, root, RefusalKey,
          {DisciplineBaseKey, DisciplineBonusMinKey, DisciplineBonusRangeKey, FavoriteRefusalKey},
          node)) {
    return {};
  }
  return {.disciplineBase = integer(reader, *node, DisciplineBaseKey),
          .disciplineBonusMin = integer(reader, *node, DisciplineBonusMinKey),
          .disciplineBonusRange = nonNegative(reader, *node, DisciplineBonusRangeKey),
          .favoriteRefusalPercent = nonNegative(reader, *node, FavoriteRefusalKey)};
}

SicknessRules readSickness(YamlReader& reader, const YamlNode& root) {
  const YamlNode* node = nullptr;
  if (!group(reader, root, SicknessKey,
             {MissedSleepHoursKey, TriesOffsetKey, TriesPercentKey, TirednessOffsetKey,
              DislikedAreaHoursKey, InjuryHoursKey, UntreatedHoursKey, OnSickHappinessKey,
              HourlyPenaltyKey},
             node)) {
    return {};
  }
  return {.missedSleepHours = positive(reader, *node, MissedSleepHoursKey),
          .triesOffset = integer(reader, *node, TriesOffsetKey),
          .triesPercent = nonNegative(reader, *node, TriesPercentKey),
          .tirednessOffset = integer(reader, *node, TirednessOffsetKey),
          .dislikedAreaHours = positive(reader, *node, DislikedAreaHoursKey),
          .injuryHours = positive(reader, *node, InjuryHoursKey),
          .untreatedHours = positive(reader, *node, UntreatedHoursKey),
          .onSickHappiness = integer(reader, *node, OnSickHappinessKey),
          .hourlyPenalty = moodChange(reader, *node, HourlyPenaltyKey)};
}

MoodRules readMoodRules(YamlReader& reader, const YamlNode& root) {
  const YamlNode* node = nullptr;
  if (!group(reader, root, MoodRulesKey,
             {ScoldDisciplineKey, ScoldHappinessKey, BoostedScoldDisciplineKey,
              BoostedScoldHappinessKey, PraiseDisciplineKey, PraiseHappinessKey, PraiseDivisorKey,
              SulkCheckKey, SulkRecoveryKey, SulkStatLossFramesKey, SulkStatLossPercentKey,
              AreaEffectFramesKey, LikedAreaKey, DislikedAreaKey, AreaTimerLimitKey},
             node)) {
    return {};
  }
  return {.scold = {.happiness = integer(reader, *node, ScoldHappinessKey),
                    .discipline = integer(reader, *node, ScoldDisciplineKey)},
          .boostedScold = {.happiness = integer(reader, *node, BoostedScoldHappinessKey),
                           .discipline = integer(reader, *node, BoostedScoldDisciplineKey)},
          .praise = {.happiness = integer(reader, *node, PraiseHappinessKey),
                     .discipline = integer(reader, *node, PraiseDisciplineKey)},
          .praiseDisciplineDivisor = positive(reader, *node, PraiseDivisorKey),
          .sulkCheckFrames = positive(reader, *node, SulkCheckKey),
          .sulkRecoveryFrames = positive(reader, *node, SulkRecoveryKey),
          .sulkStatLossFrames = positive(reader, *node, SulkStatLossFramesKey),
          .sulkStatLossPercent = nonNegative(reader, *node, SulkStatLossPercentKey),
          .areaEffectFrames = positive(reader, *node, AreaEffectFramesKey),
          .likedArea = moodChange(reader, *node, LikedAreaKey),
          .dislikedArea = moodChange(reader, *node, DislikedAreaKey),
          .areaTimerLimitFrames = positive(reader, *node, AreaTimerLimitKey)};
}

TirednessRules readTiredness(YamlReader& reader, const YamlNode& root) {
  const YamlNode* node = nullptr;
  if (!group(
          reader, root, TirednessGroupKey,
          {TiredThresholdKey, TiredHappinessKey, TiredHappinessFramesKey, SubTirednessThresholdKey},
          node)) {
    return {};
  }
  return {.tiredThreshold = nonNegative(reader, *node, TiredThresholdKey),
          .tiredHappiness = integer(reader, *node, TiredHappinessKey),
          .tiredHappinessFrames = positive(reader, *node, TiredHappinessFramesKey),
          .subTirednessThreshold = positive(reader, *node, SubTirednessThresholdKey)};
}

YearRules readYear(YamlReader& reader, const YamlNode& root) {
  const YamlNode* node = nullptr;
  if (!group(reader, root, YearKey, {HappyHappinessKey, HappyTamerKey, UnhappyTamerKey}, node)) {
    return {};
  }
  return {.happyHappiness = integer(reader, *node, HappyHappinessKey),
          .happyTamerLevelPercent = nonNegative(reader, *node, HappyTamerKey),
          .unhappyTamerLevelPercent = nonNegative(reader, *node, UnhappyTamerKey)};
}

CareStrategyNames readStrategyNames(YamlReader& reader, const YamlNode& root) {
  const YamlNode* node = nullptr;
  if (!group(reader, root, StrategiesKey, {CareMistakesKey, SicknessRollKey, ItemRefusalKey},
             node)) {
    return {};
  }
  const auto name = [&](std::string_view key) {
    const YamlNode& value = reader.field(*node, key);
    return reader.ok() ? reader.text(value) : std::string{};
  };
  return {.careMistakes = name(CareMistakesKey),
          .sicknessRoll = name(SicknessRollKey),
          .itemRefusal = name(ItemRefusalKey)};
}

CareQuirks readCareQuirks(YamlReader& reader, const YamlNode& root) {
  const YamlNode& node = reader.field(root, ruleset::QuirksKey);
  if (!reader.ok()) {
    return {};
  }
  const ruleset::Quirks quirks = ruleset::readQuirks(reader, node, {ToiletDoublesPoopInterval});
  return {.toiletDoublesPoopInterval = quirks.on(ToiletDoublesPoopInterval)};
}

} // namespace

core::Result<CareRules> readCareRules(const ruleset::Section& section) {
  YamlReader reader;
  const YamlNode& root = section.node;
  if (!reader.expectKeys(root, messages::CareSectionText,
                         {LimitsKey, StartKey, HungerRulesKey, RefusalKey, SleepRulesKey,
                          ToiletRulesKey, SicknessKey, MoodRulesKey, TirednessGroupKey, YearKey,
                          StrategiesKey, ruleset::QuirksKey})) {
    return std::unexpected{reader.error(section.file)};
  }
  CareRules rules{.limits = readLimits(reader, root),
                  .start = readStart(reader, root),
                  .hunger = readHungerRules(reader, root),
                  .refusal = readRefusal(reader, root),
                  .sleep = readSleepRules(reader, root),
                  .toilet = readToiletRules(reader, root),
                  .sickness = readSickness(reader, root),
                  .mood = readMoodRules(reader, root),
                  .tiredness = readTiredness(reader, root),
                  .year = readYear(reader, root),
                  .strategies = readStrategyNames(reader, root),
                  .quirks = readCareQuirks(reader, root)};
  return reader.finish(std::move(rules), section.file);
}

} // namespace dwe::game::partner
