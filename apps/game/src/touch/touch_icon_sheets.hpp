#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string_view>

#include "touch_icon_concept.hpp"
#include "touch_icon_cut.hpp"
#include "touch_icon_sheet.hpp"

namespace dwe::app::touch::icon_sheets {

inline constexpr std::array ConceptIcons{
    TouchIconConcept{.icon = TouchIcon::Praise, .asset = "ui/touch/icon_praise"},
    TouchIconConcept{.icon = TouchIcon::Talk, .asset = "ui/touch/icon_talk"},
    TouchIconConcept{.icon = TouchIcon::Accept, .asset = "ui/touch/icon_accept"},
    TouchIconConcept{.icon = TouchIcon::Fish, .asset = "ui/touch/icon_fish"},
    TouchIconConcept{.icon = TouchIcon::Scold, .asset = "ui/touch/icon_scold"},
    TouchIconConcept{.icon = TouchIcon::Sleep, .asset = "ui/touch/icon_sleep"},
    TouchIconConcept{.icon = TouchIcon::Items, .asset = "ui/touch/icon_items"},
    TouchIconConcept{.icon = TouchIcon::Back, .asset = "ui/touch/icon_back"},
    TouchIconConcept{.icon = TouchIcon::Player, .asset = "ui/touch/icon_player"},
    TouchIconConcept{.icon = TouchIcon::Partner, .asset = "ui/touch/icon_partner"},
};

inline constexpr std::string_view OriginalSkin = "original";
inline constexpr std::string_view RibbonSkin = "ribbon";
inline constexpr std::string_view PixelSkin = "pixel";
inline constexpr std::string_view DevvagoSkin = "devvago";

inline constexpr std::string_view DiscFieldIcons = "texture/etcdat/fi_info";
inline constexpr std::string_view PixelMenuIcons = "ui/skins/pixel/assets/menu_icons";
inline constexpr std::string_view DevvagoMenuIcons = "ui/skins/devvago/assets/menu_icons";

inline constexpr std::uint32_t DiscFieldIconsWidth = 256;
inline constexpr std::size_t DiscItemsPalette = 12;
inline constexpr std::size_t DiscCarePalette = 13;

inline constexpr std::uint32_t MenuIconsWidth = 896;
inline constexpr std::uint32_t MenuIconSide = 128;

inline constexpr std::array DiscCuts{
    TouchIconCut{.icon = TouchIcon::Praise,
                 .palette = DiscCarePalette,
                 .rect = {.x = 40, .y = 20, .width = 20, .height = 20}},
    TouchIconCut{.icon = TouchIcon::Fish,
                 .palette = DiscCarePalette,
                 .rect = {.x = 80, .y = 0, .width = 20, .height = 19}},
    TouchIconCut{.icon = TouchIcon::Scold,
                 .palette = DiscCarePalette,
                 .rect = {.x = 0, .y = 40, .width = 20, .height = 20}},
    TouchIconCut{.icon = TouchIcon::Sleep,
                 .palette = DiscCarePalette,
                 .rect = {.x = 40, .y = 40, .width = 20, .height = 20}},
    TouchIconCut{.icon = TouchIcon::Items,
                 .palette = DiscItemsPalette,
                 .rect = {.x = 0, .y = 0, .width = 20, .height = 20}},
    TouchIconCut{.icon = TouchIcon::Player,
                 .palette = DiscItemsPalette,
                 .rect = {.x = 0, .y = 20, .width = 20, .height = 20}},
    TouchIconCut{.icon = TouchIcon::Partner,
                 .palette = DiscCarePalette,
                 .rect = {.x = 40, .y = 0, .width = 20, .height = 20}},
};

// The sheet's slots, left to right: partner, item, player, praise, scold, settings, sleep.
inline constexpr std::array MenuIconCuts{
    TouchIconCut{
        .icon = TouchIcon::Partner,
        .palette = std::nullopt,
        .rect = {.x = MenuIconSide * 0, .y = 0, .width = MenuIconSide, .height = MenuIconSide}},
    TouchIconCut{
        .icon = TouchIcon::Items,
        .palette = std::nullopt,
        .rect = {.x = MenuIconSide * 1, .y = 0, .width = MenuIconSide, .height = MenuIconSide}},
    TouchIconCut{
        .icon = TouchIcon::Player,
        .palette = std::nullopt,
        .rect = {.x = MenuIconSide * 2, .y = 0, .width = MenuIconSide, .height = MenuIconSide}},
    TouchIconCut{
        .icon = TouchIcon::Praise,
        .palette = std::nullopt,
        .rect = {.x = MenuIconSide * 3, .y = 0, .width = MenuIconSide, .height = MenuIconSide}},
    TouchIconCut{
        .icon = TouchIcon::Scold,
        .palette = std::nullopt,
        .rect = {.x = MenuIconSide * 4, .y = 0, .width = MenuIconSide, .height = MenuIconSide}},
    TouchIconCut{
        .icon = TouchIcon::Sleep,
        .palette = std::nullopt,
        .rect = {.x = MenuIconSide * 6, .y = 0, .width = MenuIconSide, .height = MenuIconSide}},
};

inline constexpr std::array Sheets{
    TouchIconSheet{.skin = OriginalSkin,
                   .asset = DiscFieldIcons,
                   .width = DiscFieldIconsWidth,
                   .cuts = DiscCuts,
                   .warnsWhenMissing = true},
    TouchIconSheet{.skin = RibbonSkin,
                   .asset = DiscFieldIcons,
                   .width = DiscFieldIconsWidth,
                   .cuts = DiscCuts,
                   .warnsWhenMissing = false},
    TouchIconSheet{.skin = PixelSkin,
                   .asset = PixelMenuIcons,
                   .width = MenuIconsWidth,
                   .cuts = MenuIconCuts,
                   .warnsWhenMissing = false},
    TouchIconSheet{.skin = DevvagoSkin,
                   .asset = DevvagoMenuIcons,
                   .width = MenuIconsWidth,
                   .cuts = MenuIconCuts,
                   .warnsWhenMissing = false},
};

} // namespace dwe::app::touch::icon_sheets
