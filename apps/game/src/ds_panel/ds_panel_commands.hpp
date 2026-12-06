#pragma once

#include "ds_panel_command_context.hpp"

namespace dwe::app {

// The DS panel's settings entries (ds_select, open_dev_menu): Select presses the pad's Back once
// the settings close; the developer menu opens over a game, if it is not open yet.
void pressDsSelect(const DsPanelCommandContext& context);
void openDevMenuFromDsPanel(const DsPanelCommandContext& context);

} // namespace dwe::app
