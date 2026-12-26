#pragma once

#include <array>
#include <cstddef>
#include <string>
#include <string_view>

namespace dwe::assets {

// The hours a layered map may have a picture of, in the order of render::TimeOfDay.
inline constexpr std::array<std::string_view, 3> MapHours{"day", "dusk", "night"};
inline constexpr std::size_t DayHour = 0;
inline constexpr std::size_t NightHour = 2;

template <typename T>
using PerHour = std::array<T, MapHours.size()>;

// A picture per hour; the hours left empty show the day's, relit as the ground.
using MapHourNames = PerHour<std::string>;

} // namespace dwe::assets
