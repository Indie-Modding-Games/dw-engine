#include <PartnerMessages.hpp>
#include <PartnerStateYaml.hpp>
#include <TrainingRules.hpp>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <utility>

#include "section_reading.hpp"
#include "state/PartnerStateKeys.hpp"

namespace dwe::game::partner {

namespace {

using assets::YamlReader;
using core::YamlNode;
using messages::formatMessage;
using namespace reading;
using namespace state_keys;

template <typename Enum, std::size_t Count>
Enum readEnum(YamlReader& reader, const YamlNode& parent, std::string_view key,
              const std::array<std::string_view, Count>& names, std::string_view what) {
  const YamlNode& node = reader.field(parent, key);
  if (!reader.ok()) {
    return Enum{};
  }
  const std::string name = reader.text(node);
  for (std::size_t index = 0; index < Count; ++index) {
    if (names.at(index) == name) {
      return static_cast<Enum>(index);
    }
  }
  reader.fail(node, formatMessage(messages::UnknownEnum, what, name));
  return Enum{};
}

StatBlock readStats(YamlReader& reader, const YamlNode& parent, std::string_view key) {
  StatBlock stats;
  const YamlNode& node = reader.field(parent, key);
  if (!reader.ok() || !expectStatKeys(reader, node, key)) {
    return stats;
  }
  for (const Stat stat : AllStats) {
    stats[stat] = integer(reader, node, statName(stat));
  }
  return stats;
}

VirusBackup readVirusBackup(YamlReader& reader, const YamlNode& root) {
  const YamlNode* node = nullptr;
  if (!group(reader, root, VirusBackupKey, {SpeciesKey, VirusBackupStatsKey}, node)) {
    return {};
  }
  VirusBackup backup;
  const YamlNode& species = reader.field(*node, SpeciesKey);
  backup.species = reader.ok() ? reader.text(species) : std::string{};
  backup.stats = readStats(reader, *node, VirusBackupStatsKey);
  return backup;
}

PartnerStats readPartnerStats(YamlReader& reader, const YamlNode& root) {
  PartnerStats stats;
  const YamlNode& node = reader.field(root, StatsKey);
  if (!reader.ok() ||
      !reader.expectKeys(node, StatsKey,
                         {statName(Stat::Hp), statName(Stat::Mp), statName(Stat::Offense),
                          statName(Stat::Defense), statName(Stat::Speed), statName(Stat::Brain),
                          CurrentHpKey, CurrentMpKey},
                         {ChargeModeKey})) {
    return stats;
  }
  for (const Stat stat : AllStats) {
    stats.base[stat] = integer(reader, node, statName(stat));
  }
  stats.currentHp = integer(reader, node, CurrentHpKey);
  stats.currentMp = integer(reader, node, CurrentMpKey);
  if (node.find(ChargeModeKey) != nullptr) {
    stats.chargeMode = integer(reader, node, ChargeModeKey);
  }
  return stats;
}

Conditions readConditions(YamlReader& reader, const YamlNode& root) {
  Conditions conditions;
  const YamlNode& node = reader.field(root, ConditionsKey);
  if (!reader.ok()) {
    return conditions;
  }
  for (const YamlNode& item : reader.sequence(node, ConditionsKey)) {
    const std::string name = reader.text(item);
    const auto found = std::ranges::find(ConditionNames, name);
    if (found == ConditionNames.end()) {
      reader.fail(item, formatMessage(messages::UnknownEnum, ConditionText, name));
      continue;
    }
    conditions.set(static_cast<Condition>(found - ConditionNames.begin()));
  }
  return conditions;
}

SleepState readSleep(YamlReader& reader, const YamlNode& root) {
  const YamlNode* node = nullptr;
  if (!group(reader, root, SleepKey,
             {SleepyHourKey, SleepyMinuteKey, WakeHourKey, WakeMinuteKey, AwakeHoursKey,
              AsleepHoursKey, AwakeCutsKey, TirednessCounterKey, SleepyHoursForSicknessKey,
              MissedSleepHoursKey},
             node)) {
    return {};
  }
  return {.sleepyHour = integer(reader, *node, SleepyHourKey),
          .sleepyMinute = integer(reader, *node, SleepyMinuteKey),
          .wakeHour = integer(reader, *node, WakeHourKey),
          .wakeMinute = integer(reader, *node, WakeMinuteKey),
          .awakeHours = integer(reader, *node, AwakeHoursKey),
          .asleepHours = integer(reader, *node, AsleepHoursKey),
          .awakeCuts = integer(reader, *node, AwakeCutsKey),
          .tirednessCounter = integer(reader, *node, TirednessCounterKey),
          .sleepyHoursForSickness = integer(reader, *node, SleepyHoursForSicknessKey),
          .missedSleepHours = integer(reader, *node, MissedSleepHoursKey)};
}

HungerState readHungerState(YamlReader& reader, const YamlNode& root) {
  const YamlNode* node = nullptr;
  if (!group(reader, root, HungerKey,
             {FoodLevelKey, NextHungerHourKey, WindowStepsKey, EnergyKey, EmptyStomachKey,
              RefusedFavoriteKey, TiredHungerFramesKey},
             node)) {
    return {};
  }
  return {.foodLevel = integer(reader, *node, FoodLevelKey),
          .nextHungerHour = integer(reader, *node, NextHungerHourKey),
          .windowSteps = integer(reader, *node, WindowStepsKey),
          .energy = integer(reader, *node, EnergyKey),
          .emptyStomachMinutes = integer(reader, *node, EmptyStomachKey),
          .refusedFavorite = flag(reader, *node, RefusedFavoriteKey),
          .tiredHungerFrames = integer(reader, *node, TiredHungerFramesKey)};
}

ToiletState readToilet(YamlReader& reader, const YamlNode& root) {
  const YamlNode& node = reader.field(root, ToiletKey);
  if (!reader.ok() ||
      !reader.expectKeys(node, ToiletKey, {PoopLevelKey, UrgeFramesKey, VirusBarKey},
                         {WildPoopDueKey})) {
    return {};
  }
  const YamlNode* due = node.find(WildPoopDueKey);
  return {.poopLevel = integer(reader, node, PoopLevelKey),
          .urgeFrames = integer(reader, node, UrgeFramesKey),
          .virusBar = integer(reader, node, VirusBarKey),
          .wildPoopDue = due != nullptr && reader.boolean(*due)};
}

HealthState readHealth(YamlReader& reader, const YamlNode& root) {
  const YamlNode* node = nullptr;
  if (!group(reader, root, HealthKey,
             {SicknessTriesKey, SickHoursKey, InjuredHoursKey, TimesSickKey}, node)) {
    return {};
  }
  return {.sicknessTries = integer(reader, *node, SicknessTriesKey),
          .sickHours = integer(reader, *node, SickHoursKey),
          .injuredHours = integer(reader, *node, InjuredHoursKey),
          .timesSick = integer(reader, *node, TimesSickKey)};
}

MoodState readMoodState(YamlReader& reader, const YamlNode& root) {
  const YamlNode* node = nullptr;
  if (!group(reader, root, MoodKey,
             {HappinessKey, DisciplineKey, TirednessKey, SubTirednessKey, AreaFramesKey,
              ScoldBoostKey},
             node)) {
    return {};
  }
  return {.happiness = integer(reader, *node, HappinessKey),
          .discipline = integer(reader, *node, DisciplineKey),
          .tiredness = integer(reader, *node, TirednessKey),
          .subTiredness = integer(reader, *node, SubTirednessKey),
          .areaFrames = integer(reader, *node, AreaFramesKey),
          .scoldBoost =
              readEnum<ScoldBoost>(reader, *node, ScoldBoostKey, ScoldBoostNames, ScoldBoostText)};
}

LifeState readLife(YamlReader& reader, const YamlNode& root) {
  const YamlNode* node = nullptr;
  if (!group(reader, root, LifeKey,
             {RemainingLifetimeKey, AgeKey, LivesKey, ProtectedHourKey, PhaseKey}, node)) {
    return {};
  }
  LifeState life;
  life.remainingLifetime = integer(reader, *node, RemainingLifetimeKey);
  life.age = integer(reader, *node, AgeKey);
  life.lives = integer(reader, *node, LivesKey);
  const YamlNode& hour = reader.field(*node, ProtectedHourKey);
  if (reader.ok()) {
    life.protectedHour = reader.optionalInteger<std::int32_t>(hour);
  }
  life.phase = readEnum<LifePhase>(reader, *node, PhaseKey, PhaseNames, PhaseText);
  return life;
}

EvolutionCounters readEvolution(YamlReader& reader, const YamlNode& root) {
  const YamlNode* node = nullptr;
  if (!group(reader, root, EvolutionKey, {CareMistakesKey, BattlesKey, HoursKey, FishCaughtKey},
             node)) {
    return {};
  }
  return {.careMistakes = integer(reader, *node, CareMistakesKey),
          .battles = integer(reader, *node, BattlesKey),
          .hours = integer(reader, *node, HoursKey),
          .fishCaught = integer(reader, *node, FishCaughtKey)};
}

TrainingState readTraining(YamlReader& reader, const YamlNode& root) {
  const YamlNode* node = nullptr;
  if (!group(reader, root, TrainingKey, {BoostKey, YoungSessionsKey}, node)) {
    return {};
  }
  TrainingState training;
  const YamlNode* boost = nullptr;
  if (group(reader, *node, BoostKey, {BoostStatsKey, BoostValueKey, BoostFramesKey}, boost)) {
    const YamlNode& stats = reader.field(*boost, BoostStatsKey);
    if (reader.ok()) {
      for (const YamlNode& item : reader.sequence(stats, BoostStatsKey)) {
        if (const std::optional<Stat> found = stat(reader, item)) {
          training.boost.stats.add(*found);
        }
      }
    }
    training.boost.value = integer(reader, *boost, BoostValueKey);
    training.boost.frames = integer(reader, *boost, BoostFramesKey);
  }
  training.youngSessions = readStats(reader, *node, YoungSessionsKey);
  return training;
}

} // namespace

core::Result<PartnerState> fromYaml(const YamlNode& node) {
  YamlReader reader;
  if (!reader.expectKeys(node, messages::StateText,
                         {VersionKey, SpeciesKey, StatsKey, ConditionsKey, SleepKey, HungerKey,
                          ToiletKey, HealthKey, MoodKey, LifeKey, EvolutionKey, TrainingKey,
                          WeightKey, VirusBackupKey},
                         {LineKey, LineageKey})) {
    return std::unexpected{reader.error(messages::StateText)};
  }
  const std::int32_t version = integer(reader, node, VersionKey);
  if (reader.ok() && version != PartnerStateVersion) {
    reader.fail(node.find(VersionKey) != nullptr ? *node.find(VersionKey) : node,
                formatMessage(messages::UnsupportedVersion, version, PartnerStateVersion));
  }
  PartnerState state;
  const YamlNode& species = reader.field(node, SpeciesKey);
  state.species = reader.ok() ? reader.text(species) : std::string{};
  state.stats = readPartnerStats(reader, node);
  state.conditions = readConditions(reader, node);
  state.sleep = readSleep(reader, node);
  state.hunger = readHungerState(reader, node);
  state.toilet = readToilet(reader, node);
  state.health = readHealth(reader, node);
  state.mood = readMoodState(reader, node);
  state.life = readLife(reader, node);
  state.evolution = readEvolution(reader, node);
  state.training = readTraining(reader, node);
  state.weight = integer(reader, node, WeightKey);
  state.virusBackup = readVirusBackup(reader, node);
  if (const YamlNode* line = node.find(LineKey); line != nullptr) {
    for (const YamlNode& form : reader.sequence(*line, LineKey)) {
      state.line.push_back(reader.text(form));
    }
  }
  if (const YamlNode* lineage = node.find(LineageKey); lineage != nullptr) {
    for (const YamlNode& life : reader.sequence(*lineage, LineageKey)) {
      std::vector<std::string>& forms = state.lineage.emplace_back();
      for (const YamlNode& form : reader.sequence(life, LineageKey)) {
        forms.push_back(reader.text(form));
      }
    }
  }
  return reader.finish(std::move(state), messages::StateText);
}

} // namespace dwe::game::partner
