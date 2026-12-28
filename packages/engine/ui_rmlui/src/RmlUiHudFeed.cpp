#include <UiHostTypes.hpp>

#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>

#include "RmlUiCalls.hpp"
#include "UiCore.hpp"

namespace dwe::ui {

void RmlUiHudFeed::setMinimap(const MinimapGrid& grid, std::string_view mapNameKey) {
  core_.minimap.show(grid, mapNameKey, core_.rml.sources);
  for (auto& [name, document] : core_.documents.entries) {
    core_.minimap.showName(*document.element, core_.host.text, core_.layout.wholeWords);
  }
  core_.markers.forgetShown();
}

void RmlUiHudFeed::setMinimapMarkers(const MinimapMarker& player,
                                     const std::optional<MinimapMarker>& partner,
                                     std::span<const MinimapMarker> enemies,
                                     std::span<const MinimapMarker> items) {
  core_.markers.place(core_.documents.entries, core_.minimap, player, partner, enemies, items);
}

void RmlUiHudFeed::setMinimapMarks(std::span<const MinimapMark> marks) {
  core_.markers.setMarks(marks);
}

std::string RmlUiHudFeed::setGeneratedImage(std::string_view name, Image image) {
  return core_.rml.setGeneratedImage(name, std::move(image));
}

void RmlUiHudFeed::setSplit(const ScreenSplit& split) {
  core_.layout.split.setSplit(split);
}

void RmlUiHudFeed::setPanelHome(std::string_view name) {
  core_.layout.split.setPanelHome(name);
}

void RmlUiHudFeed::setTouchFan(bool open) {
  core_.layout.split.setTouchFan(open);
}

} // namespace dwe::ui
