#pragma once

#include <CommandId.hpp>
#include <dwe/input/touch/controls/fan_commands.hpp>

#include <array>
#include <string_view>

#include "fan_command_route.hpp"
#include "partner/menu/PartnerMenu.hpp"

namespace dwe::app::touch {

inline constexpr std::array FanCommandRoutes{
    FanCommandRoute{.fanCommand = input::touch::PraiseCommand,
                    .command = contract::CommandId::Praise,
                    .partnerMenuPage = {}},
    FanCommandRoute{.fanCommand = input::touch::ScoldCommand,
                    .command = contract::CommandId::Scold,
                    .partnerMenuPage = {}},
    FanCommandRoute{.fanCommand = input::touch::SleepCommand,
                    .command = contract::CommandId::Sleep,
                    .partnerMenuPage = {}},
    FanCommandRoute{.fanCommand = input::touch::BagCommand,
                    .command = contract::CommandId::OpenPartnerMenu,
                    .partnerMenuPage = PartnerMenuItemsPage},
    FanCommandRoute{.fanCommand = input::touch::PartnerCommand,
                    .command = contract::CommandId::OpenPartnerMenu,
                    .partnerMenuPage = PartnerMenuStatusPage},
};

} // namespace dwe::app::touch
