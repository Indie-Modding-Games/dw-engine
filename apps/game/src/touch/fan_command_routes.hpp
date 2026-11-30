#pragma once

#include <dwe/input/touch/controls/fan_commands.hpp>

#include <array>
#include <string_view>

#include "../partner_menu.hpp"
#include "fan_command_route.hpp"

namespace dwe::app::touch {

inline constexpr std::array FanCommandRoutes{
    FanCommandRoute{.fanCommand = input::touch::BagCommand,
                    .partnerMenuPage = PartnerMenuItemsPage},
    FanCommandRoute{.fanCommand = input::touch::PartnerCommand,
                    .partnerMenuPage = PartnerMenuStatusPage},
};

} // namespace dwe::app::touch
