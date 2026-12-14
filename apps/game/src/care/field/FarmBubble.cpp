#include "care/field/FarmBubble.hpp"

#include <algorithm>

namespace dwe::app {
namespace {

std::string entry(std::string_view field) {
  return std::string{FarmBubbleList} + "." + std::string{field};
}

} // namespace

bool harvestWaits(const FarmHarvest& harvest) {
  return harvest.daysSinceMeat >= 1 || !harvest.talkedBefore;
}

bool isFarmMap(std::string_view mapId) {
  return std::ranges::contains(FarmMaps, mapId);
}

FarmBubble farmBubbleOf(bool shown, const FarmHarvest& harvest,
                        std::optional<screens::WindowFraction> farmer) {
  if (!shown || !harvestWaits(harvest) || !farmer || !screens::onWindow(*farmer)) {
    return {};
  }
  return {.visible = true,
          .x = screens::windowPercent(farmer->x),
          .y = screens::windowPercent(farmer->y),
          .icon = {},
          .iconRect = {}};
}

screens::ScreenSettings settingsOf(const FarmBubble& bubble) {
  return {
      {.name = entry("visible"), .value = bubble.visible},
      {.name = entry("x"), .value = bubble.x},
      {.name = entry("y"), .value = bubble.y},
      {.name = entry("icon"), .value = bubble.icon},
      {.name = entry("icon_rect"), .value = bubble.iconRect},
  };
}

} // namespace dwe::app
