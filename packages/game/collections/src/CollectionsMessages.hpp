#pragma once

#include <CoreMessage.hpp>

#include <string_view>

namespace dwe::game::collections::messages {

inline constexpr std::string_view AwardListText = "a medal's award list";
inline constexpr std::string_view AwardConditionText = "an award condition";
inline constexpr std::string_view AwardStatsText = "an award's stats";
inline constexpr std::string_view AwardListEmpty = "an award list needs at least one condition";
inline constexpr std::string_view AwardNeedsOneTest =
    "an award condition needs either at_least or exactly";
inline constexpr std::string_view AwardKindUnknown = "unknown award kind '{}'";
inline constexpr std::string_view AwardKeyUnknown = "unknown award key '{}'";

inline constexpr std::string_view CupEntryText = "a cup's entry rules";
inline constexpr std::string_view CupEntryNameUnknown = "unknown {} '{}'";
inline constexpr std::string_view CupDaysText = "a cup's days";
inline constexpr std::string_view CurlingTeamsOutOfRange = "a curling cup takes {} to {} teams";
inline constexpr std::string_view CupDayOutOfCycle = "cup day {} is outside the cycle";

} // namespace dwe::game::collections::messages
