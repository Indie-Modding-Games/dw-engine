#pragma once

#include <string_view>

namespace dwe::app {

// The DS panel's settings screen (ui/ds_settings) and the commands its entries send.
inline constexpr std::string_view DsSettingsDocument = "ds_settings";
inline constexpr std::string_view DsSelectCommand = "ds_select";
inline constexpr std::string_view OpenDevMenuCommand = "open_dev_menu";

} // namespace dwe::app
