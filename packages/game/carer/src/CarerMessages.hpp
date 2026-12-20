#pragma once

#include <string_view>

namespace dwe::game::carer::messages {

inline constexpr std::string_view SectionText = "the poop_care section";
inline constexpr std::string_view PointsText = "points";
inline constexpr std::string_view LevelText = "a level";
inline constexpr std::string_view PrizeText = "a prize";
inline constexpr std::string_view ItemText = "an item";
inline constexpr std::string_view StreakText = "a streak";
inline constexpr std::string_view RareText = "a rare item";
inline constexpr std::string_view PraiseText = "praise";
inline constexpr std::string_view AchievementsText = "achievements";
inline constexpr std::string_view RewardsText =
    "achievements.rewards must map achievement ids to prizes";
inline constexpr std::string_view UnknownAchievement = "rewards: '{}' is no achievement";

inline constexpr std::string_view NotPositive = "{} must be more than zero";
inline constexpr std::string_view Negative = "{} cannot be below zero";
inline constexpr std::string_view NotPercent = "{} must be from 0 to 100";
inline constexpr std::string_view UnknownGift =
    "gift '{}' is none of missing_card, evolution_item, rare_item";
inline constexpr std::string_view NoLevels = "{}: poop_care needs at least one level";
inline constexpr std::string_view FirstLevel = "{}: the first level must start at 0";
inline constexpr std::string_view LevelOrder =
    "{}: level '{}' starts at {}, not after the level before it";
inline constexpr std::string_view StreakOrder =
    "{}: the streak of {} days must come after a shorter one";
inline constexpr std::string_view NoRareItems = "{}: poop_care needs at least one rare item";

} // namespace dwe::game::carer::messages
