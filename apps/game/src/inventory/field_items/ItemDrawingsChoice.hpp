#pragma once

#include <sprites/ItemSprites.hpp>

#include <optional>
#include <string_view>

namespace dwe::app {

// The items' drawings for a skin and an item style (ItemArtSetting), as its screens choose them
// (ui/common/disc_art.lua); nullopt for the disc's icons.
[[nodiscard]] std::optional<ItemDrawings> itemDrawingsOf(std::string_view skin,
                                                         std::string_view itemArt);

} // namespace dwe::app
