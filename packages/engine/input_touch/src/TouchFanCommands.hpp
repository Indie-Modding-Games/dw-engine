#pragma once

#include <array>
#include <string_view>

namespace dwe::input::touch {

inline constexpr std::string_view PraiseCommand = "praise";
inline constexpr std::string_view ScoldCommand = "scold";
inline constexpr std::string_view SleepCommand = "sleep";
inline constexpr std::string_view BagCommand = "bag";
inline constexpr std::string_view PartnerCommand = "partner";

inline constexpr std::array<std::string_view, 5> FanCommands{
    PraiseCommand, ScoldCommand, SleepCommand, BagCommand, PartnerCommand};

} // namespace dwe::input::touch
