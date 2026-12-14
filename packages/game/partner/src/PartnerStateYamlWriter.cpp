#include <PartnerMessages.hpp>
#include <PartnerStateYaml.hpp>
#include <TrainingRules.hpp>

#include <array>
#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "section_reading.hpp"
#include "state/PartnerStateKeys.hpp"

namespace dwe::game::partner {

namespace {

using core::YamlNode;
using messages::formatMessage;
using reading::DisciplineKey;
using reading::HappinessKey;
using reading::TirednessKey;
using namespace state_keys;

YamlNode number(std::int64_t value) {
  return YamlNode::scalar(std::to_string(value));
}

YamlNode text(std::string_view value) {
  return YamlNode::scalar(std::string{value}, YamlNode::ScalarStyle::Quoted);
}

void put(YamlNode& mapping, std::string_view key, std::int64_t value) {
  mapping.set(std::string{key}, number(value));
}

YamlNode statsNode(const StatBlock& stats) {
  YamlNode node = YamlNode::mapping();
  for (const Stat stat : AllStats) {
    put(node, statName(stat), stats[stat]);
  }
  return node;
}

template <typename Enum, std::size_t Count>
YamlNode enumNode(const std::array<std::string_view, Count>& names, Enum value) {
  return YamlNode::scalar(std::string{names.at(static_cast<std::size_t>(value))});
}

YamlNode virusBackupNode(const VirusBackup& backup) {
  YamlNode node = YamlNode::mapping();
  node.set(std::string{SpeciesKey}, text(backup.species));
  node.set(std::string{VirusBackupStatsKey}, statsNode(backup.stats));
  return node;
}

YamlNode sleepNode(const SleepState& sleep) {
  YamlNode node = YamlNode::mapping();
  put(node, SleepyHourKey, sleep.sleepyHour);
  put(node, SleepyMinuteKey, sleep.sleepyMinute);
  put(node, WakeHourKey, sleep.wakeHour);
  put(node, WakeMinuteKey, sleep.wakeMinute);
  put(node, AwakeHoursKey, sleep.awakeHours);
  put(node, AsleepHoursKey, sleep.asleepHours);
  put(node, AwakeCutsKey, sleep.awakeCuts);
  put(node, TirednessCounterKey, sleep.tirednessCounter);
  put(node, SleepyHoursForSicknessKey, sleep.sleepyHoursForSickness);
  put(node, MissedSleepHoursKey, sleep.missedSleepHours);
  return node;
}

YamlNode hungerNode(const HungerState& hunger) {
  YamlNode node = YamlNode::mapping();
  put(node, FoodLevelKey, hunger.foodLevel);
  put(node, NextHungerHourKey, hunger.nextHungerHour);
  put(node, WindowStepsKey, hunger.windowSteps);
  put(node, EnergyKey, hunger.energy);
  put(node, EmptyStomachKey, hunger.emptyStomachMinutes);
  node.set(std::string{RefusedFavoriteKey},
           YamlNode::scalar(std::string{hunger.refusedFavorite ? TrueText : FalseText}));
  put(node, TiredHungerFramesKey, hunger.tiredHungerFrames);
  return node;
}

YamlNode toiletNode(const ToiletState& toilet) {
  YamlNode node = YamlNode::mapping();
  put(node, PoopLevelKey, toilet.poopLevel);
  put(node, UrgeFramesKey, toilet.urgeFrames);
  put(node, VirusBarKey, toilet.virusBar);
  node.set(std::string{WildPoopDueKey},
           YamlNode::scalar(std::string{toilet.wildPoopDue ? TrueText : FalseText}));
  return node;
}

YamlNode healthNode(const HealthState& health) {
  YamlNode node = YamlNode::mapping();
  put(node, SicknessTriesKey, health.sicknessTries);
  put(node, SickHoursKey, health.sickHours);
  put(node, InjuredHoursKey, health.injuredHours);
  put(node, TimesSickKey, health.timesSick);
  return node;
}

YamlNode moodNode(const MoodState& mood) {
  YamlNode node = YamlNode::mapping();
  put(node, HappinessKey, mood.happiness);
  put(node, DisciplineKey, mood.discipline);
  put(node, TirednessKey, mood.tiredness);
  put(node, SubTirednessKey, mood.subTiredness);
  put(node, AreaFramesKey, mood.areaFrames);
  node.set(std::string{ScoldBoostKey}, enumNode(ScoldBoostNames, mood.scoldBoost));
  return node;
}

YamlNode lifeNode(const LifeState& life) {
  YamlNode node = YamlNode::mapping();
  put(node, RemainingLifetimeKey, life.remainingLifetime);
  put(node, AgeKey, life.age);
  put(node, LivesKey, life.lives);
  node.set(std::string{ProtectedHourKey}, life.protectedHour
                                              ? number(*life.protectedHour)
                                              : YamlNode::scalar(std::string{NullText}));
  node.set(std::string{PhaseKey}, enumNode(PhaseNames, life.phase));
  return node;
}

YamlNode evolutionNode(const EvolutionCounters& evolution) {
  YamlNode node = YamlNode::mapping();
  put(node, CareMistakesKey, evolution.careMistakes);
  put(node, BattlesKey, evolution.battles);
  put(node, HoursKey, evolution.hours);
  put(node, FishCaughtKey, evolution.fishCaught);
  return node;
}

YamlNode trainingNode(const TrainingState& training) {
  YamlNode boost = YamlNode::mapping();
  YamlNode stats = YamlNode::sequence();
  for (const Stat stat : AllStats) {
    if (training.boost.stats.contains(stat)) {
      stats.append(YamlNode::scalar(std::string{statName(stat)}));
    }
  }
  boost.set(std::string{BoostStatsKey}, std::move(stats));
  put(boost, BoostValueKey, training.boost.value);
  put(boost, BoostFramesKey, training.boost.frames);
  YamlNode node = YamlNode::mapping();
  node.set(std::string{BoostKey}, std::move(boost));
  node.set(std::string{YoungSessionsKey}, statsNode(training.youngSessions));
  return node;
}

YamlNode lineageNode(const std::vector<std::vector<std::string>>& lineage) {
  YamlNode lives = YamlNode::sequence();
  for (const std::vector<std::string>& forms : lineage) {
    YamlNode life = YamlNode::sequence();
    for (const std::string& form : forms) {
      life.append(text(form));
    }
    lives.append(std::move(life));
  }
  return lives;
}

} // namespace

YamlNode toYaml(const PartnerState& state) {
  YamlNode root = YamlNode::mapping();
  put(root, VersionKey, PartnerStateVersion);
  root.set(std::string{SpeciesKey}, text(state.species));
  YamlNode stats = statsNode(state.stats.base);
  put(stats, CurrentHpKey, state.stats.currentHp);
  put(stats, CurrentMpKey, state.stats.currentMp);
  // Written only when it is not the 0 every partner has, so saves stay as they were.
  if (state.stats.chargeMode != 0) {
    put(stats, ChargeModeKey, state.stats.chargeMode);
  }
  root.set(std::string{StatsKey}, std::move(stats));
  YamlNode conditions = YamlNode::sequence();
  for (std::size_t index = 0; index < ConditionCount; ++index) {
    if (state.conditions.has(static_cast<Condition>(index))) {
      conditions.append(YamlNode::scalar(std::string{ConditionNames.at(index)}));
    }
  }
  root.set(std::string{ConditionsKey}, std::move(conditions));
  root.set(std::string{SleepKey}, sleepNode(state.sleep));
  root.set(std::string{HungerKey}, hungerNode(state.hunger));
  root.set(std::string{ToiletKey}, toiletNode(state.toilet));
  root.set(std::string{HealthKey}, healthNode(state.health));
  root.set(std::string{MoodKey}, moodNode(state.mood));
  root.set(std::string{LifeKey}, lifeNode(state.life));
  root.set(std::string{EvolutionKey}, evolutionNode(state.evolution));
  root.set(std::string{TrainingKey}, trainingNode(state.training));
  put(root, WeightKey, state.weight);
  root.set(std::string{VirusBackupKey}, virusBackupNode(state.virusBackup));
  if (!state.line.empty()) {
    YamlNode line = YamlNode::sequence();
    for (const std::string& form : state.line) {
      line.append(text(form));
    }
    root.set(std::string{LineKey}, std::move(line));
  }
  if (!state.lineage.empty()) {
    root.set(std::string{LineageKey}, lineageNode(state.lineage));
  }
  return root;
}

core::Result<YamlNode> addVirusBackupSpecies(YamlNode state) {
  const YamlNode* stats = state.isMapping() ? state.find(VirusBackupKey) : nullptr;
  if (stats == nullptr) {
    return core::fail(formatMessage(messages::MissingStateKey, VirusBackupKey));
  }
  YamlNode backup = YamlNode::mapping();
  backup.set(std::string{SpeciesKey}, text({}));
  backup.set(std::string{VirusBackupStatsKey}, *stats);
  state.set(std::string{VirusBackupKey}, std::move(backup));
  put(state, VersionKey, VirusBackupSpeciesVersion);
  return state;
}

} // namespace dwe::game::partner
