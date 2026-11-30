#pragma once

#include <string_view>

#include "ds_panel_command_context.hpp"

namespace dwe::app {

// Runs a command of the DS panel's settings; false for a command that is not one of them.
[[nodiscard]] bool handleDsPanelCommand(std::string_view name,
                                        const DsPanelCommandContext& context);

} // namespace dwe::app
