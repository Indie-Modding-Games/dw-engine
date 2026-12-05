#include <UiHudFeed.hpp>

#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>

#include "UiCore.hpp"

namespace dwe::ui {

void UiHudFeed::setMinimap(const MinimapGrid& grid, std::string_view mapNameKey) {
  core_.minimap.show(grid, mapNameKey, core_.rml.sources);
  for (auto& [name, document] : core_.documents.entries) {
    core_.minimap.showName(*document.element, *core_.texts.catalog, core_.layout.wholeWords);
  }
  core_.markers.forgetShown();
}

void UiHudFeed::setMinimapMarkers(const MinimapMarker& player,
                                  const std::optional<MinimapMarker>& partner,
                                  std::span<const MinimapMarker> enemies,
                                  std::span<const MinimapMarker> items) {
  core_.markers.place(core_.documents.entries, core_.minimap, player, partner, enemies, items);
}

std::string UiHudFeed::setGeneratedImage(std::string_view name, assets::Image image) {
  return core_.rml.setGeneratedImage(name, std::move(image));
}

void UiHudFeed::setSplit(const ScreenSplit& split) {
  core_.layout.split.setSplit(split);
}

void UiHudFeed::setPanelHome(std::string_view name) {
  core_.layout.split.setPanelHome(name);
}

void UiHudFeed::setTouchFan(bool open) {
  core_.layout.split.setTouchFan(open);
}

} // namespace dwe::ui
