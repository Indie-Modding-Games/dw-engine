#include "inventory/field_items/ItemDrawingsChoice.hpp"

#include "core/settings/StyleOptions.hpp"

namespace dwe::app {

namespace {

constexpr std::string_view OriginalSkin = "original";
constexpr std::string_view PixelSkin = "pixel";
constexpr ItemDrawings SmoothItems{.image = "/ui/icons/items", .side = 96};
constexpr ItemDrawings PixelItems{.image = "/ui/skins/pixel/assets/items", .side = 48};

} // namespace

std::optional<ItemDrawings> itemDrawingsOf(std::string_view skin, std::string_view itemArt) {
  if (skin == OriginalSkin || itemArt == ClassicStyle) {
    return std::nullopt;
  }
  return skin == PixelSkin ? PixelItems : SmoothItems;
}

} // namespace dwe::app
