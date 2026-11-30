#pragma once

#include <dwe/platform/events.hpp>

#include <string_view>

namespace dwe::input::touch {

inline constexpr platform::GamepadId TouchPadId = 0xFFFFFF00U;
inline constexpr std::string_view TouchPadName = "Touch controls";
inline constexpr int MaxMenuActions = 3;

} // namespace dwe::input::touch
