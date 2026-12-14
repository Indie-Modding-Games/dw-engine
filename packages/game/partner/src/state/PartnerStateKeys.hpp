#pragma once

#include <PartnerState.hpp>

#include <array>
#include <string_view>

// The keys and names of the saved partner state (PartnerStateYaml.hpp).
namespace dwe::game::partner::state_keys {

inline constexpr std::string_view NullText = "null";
inline constexpr std::string_view TrueText = "true";
inline constexpr std::string_view FalseText = "false";

inline constexpr std::string_view VersionKey = "version";
inline constexpr std::string_view SpeciesKey = "species";
inline constexpr std::string_view StatsKey = "stats";
inline constexpr std::string_view CurrentHpKey = "current_hp";
inline constexpr std::string_view CurrentMpKey = "current_mp";
inline constexpr std::string_view ChargeModeKey = "charge_mode";
inline constexpr std::string_view ConditionsKey = "conditions";
inline constexpr std::string_view SleepKey = "sleep";
inline constexpr std::string_view HungerKey = "hunger";
inline constexpr std::string_view ToiletKey = "toilet";
inline constexpr std::string_view HealthKey = "health";
inline constexpr std::string_view MoodKey = "mood";
inline constexpr std::string_view LifeKey = "life";
inline constexpr std::string_view EvolutionKey = "evolution";
inline constexpr std::string_view TrainingKey = "training";
inline constexpr std::string_view WeightKey = "weight";
inline constexpr std::string_view VirusBackupKey = "virus_backup";
inline constexpr std::string_view LineKey = "line";
inline constexpr std::string_view LineageKey = "lineage";
inline constexpr std::string_view VirusBackupStatsKey = "stats";

inline constexpr std::string_view SleepyHourKey = "sleepy_hour";
inline constexpr std::string_view SleepyMinuteKey = "sleepy_minute";
inline constexpr std::string_view WakeHourKey = "wake_hour";
inline constexpr std::string_view WakeMinuteKey = "wake_minute";
inline constexpr std::string_view AwakeHoursKey = "awake_hours";
inline constexpr std::string_view AsleepHoursKey = "asleep_hours";
inline constexpr std::string_view AwakeCutsKey = "awake_cuts";
inline constexpr std::string_view TirednessCounterKey = "tiredness_counter";
inline constexpr std::string_view SleepyHoursForSicknessKey = "sleepy_hours_for_sickness";
inline constexpr std::string_view MissedSleepHoursKey = "missed_sleep_hours";

inline constexpr std::string_view FoodLevelKey = "food_level";
inline constexpr std::string_view NextHungerHourKey = "next_hunger_hour";
inline constexpr std::string_view WindowStepsKey = "window_steps";
inline constexpr std::string_view EnergyKey = "energy";
inline constexpr std::string_view EmptyStomachKey = "empty_stomach_minutes";
inline constexpr std::string_view RefusedFavoriteKey = "refused_favorite";
inline constexpr std::string_view TiredHungerFramesKey = "tired_hunger_frames";

inline constexpr std::string_view PoopLevelKey = "poop_level";
inline constexpr std::string_view UrgeFramesKey = "urge_frames";
inline constexpr std::string_view VirusBarKey = "virus_bar";
// Optional: saves from before it have no pile waiting for its scene.
inline constexpr std::string_view WildPoopDueKey = "wild_poop_due";

inline constexpr std::string_view SicknessTriesKey = "sickness_tries";
inline constexpr std::string_view SickHoursKey = "sick_hours";
inline constexpr std::string_view InjuredHoursKey = "injured_hours";
inline constexpr std::string_view TimesSickKey = "times_sick";

inline constexpr std::string_view SubTirednessKey = "sub_tiredness";
inline constexpr std::string_view AreaFramesKey = "area_frames";
inline constexpr std::string_view ScoldBoostKey = "scold_boost";

inline constexpr std::string_view RemainingLifetimeKey = "remaining_lifetime";
inline constexpr std::string_view AgeKey = "age";
inline constexpr std::string_view LivesKey = "lives";
inline constexpr std::string_view ProtectedHourKey = "protected_hour";
inline constexpr std::string_view PhaseKey = "phase";

inline constexpr std::string_view CareMistakesKey = "care_mistakes";
inline constexpr std::string_view BattlesKey = "battles";
inline constexpr std::string_view HoursKey = "hours";
inline constexpr std::string_view FishCaughtKey = "fish_caught";

inline constexpr std::string_view BoostKey = "boost";
inline constexpr std::string_view BoostStatsKey = "stats";
inline constexpr std::string_view BoostValueKey = "value";
inline constexpr std::string_view BoostFramesKey = "frames";
inline constexpr std::string_view YoungSessionsKey = "young_sessions";

inline constexpr std::string_view ConditionText = "condition";
inline constexpr std::string_view ScoldBoostText = "scold boost";
inline constexpr std::string_view PhaseText = "life phase";

inline constexpr std::array<std::string_view, ConditionCount> ConditionNames{
    "sleepy", "tired", "hungry", "needs_toilet", "sulking", "injured", "sick"};
inline constexpr std::array<std::string_view, 3> ScoldBoostNames{"none", "ready", "used"};
inline constexpr std::array<std::string_view, 3> PhaseNames{"alive", "died_naturally",
                                                            "died_otherwise"};

} // namespace dwe::game::partner::state_keys
