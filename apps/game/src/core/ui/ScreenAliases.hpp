#pragma once

#include <UiDesc.hpp>

#include <array>

#include "common.hpp"

namespace dwe::app {

// The screens whose documents keep an older name than the contract's (UiDesc::screenAliases).
inline constexpr std::array ScreenAliases{
    ui::UiScreenAlias{.screen = DigiBuddyDocument, .contract = "panel_home"},
};

} // namespace dwe::app
