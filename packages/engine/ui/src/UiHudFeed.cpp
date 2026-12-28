#include <UiHudFeed.hpp>

#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>

namespace dwe::ui {

void UiHudFeed::setMinimap(const MinimapGrid& grid, std::string_view mapNameKey) {
  calls_.setMinimap(grid, mapNameKey);
}

void UiHudFeed::setMinimapMarkers(const MinimapMarker& player,
                                  const std::optional<MinimapMarker>& partner,
                                  std::span<const MinimapMarker> enemies,
                                  std::span<const MinimapMarker> items) {
  calls_.setMinimapMarkers(player, partner, enemies, items);
}

void UiHudFeed::setMinimapMarks(std::span<const MinimapMark> marks) {
  calls_.setMinimapMarks(marks);
}

std::string UiHudFeed::setGeneratedImage(std::string_view name, assets::Image image) {
  return calls_.setGeneratedImage(name, std::move(image));
}

void UiHudFeed::setSplit(const ScreenSplit& split) {
  calls_.setSplit(split);
}

void UiHudFeed::setPanelHome(std::string_view name) {
  calls_.setPanelHome(name);
}

void UiHudFeed::setTouchFan(bool open) {
  calls_.setTouchFan(open);
}

} // namespace dwe::ui
