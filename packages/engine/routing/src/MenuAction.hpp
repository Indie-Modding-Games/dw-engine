#pragma once

#include <ArgumentConversion.hpp>

#include <array>
#include <cstdint>

namespace dwe::routing {

// The moves a menu's keys and buttons send as a command's text ("up", "confirm"...).
enum class MenuAction : std::uint8_t { Up, Down, Left, Right, Confirm, Cancel };

inline constexpr std::array<NamedValue<MenuAction>, 6> MenuActionNames{{
    {.name = "up", .value = MenuAction::Up},
    {.name = "down", .value = MenuAction::Down},
    {.name = "left", .value = MenuAction::Left},
    {.name = "right", .value = MenuAction::Right},
    {.name = "confirm", .value = MenuAction::Confirm},
    {.name = "cancel", .value = MenuAction::Cancel},
}};

using MenuActions = NamedValues<MenuActionNames>;

} // namespace dwe::routing
