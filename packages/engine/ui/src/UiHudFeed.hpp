#pragma once

#include <AssetsImage.hpp>
#include <UiMinimap.hpp>
#include <UiTypes.hpp>

#include <optional>
#include <span>
#include <string>
#include <string_view>

namespace dwe::ui {

struct UiCore;

// What the app feeds the HUD and the screen layout: the minimap and its markers, the images it
// makes, and the DS format's halves.
class UiHudFeed {
public:
  // Replaces the minimap with a new map's: its walkable area and the key of its name
  // (localization::mapNameKey; empty for none), shown in the hud:: elements.
  void setMinimap(const MinimapGrid& grid, std::string_view mapNameKey);

  // Moves the minimap markers (hud::MinimapPlayer and hud::MinimapPartner), the enemies' dots
  // (hud::MinimapEnemies) and the ground items' marks (hud::MinimapItems; their facing is not
  // drawn), every frame. Markers that did not move cost nothing.
  void setMinimapMarkers(const MinimapMarker& player, const std::optional<MinimapMarker>& partner,
                         std::span<const MinimapMarker> enemies = {},
                         std::span<const MinimapMarker> items = {});

  // Gives the documents an image the app made (the island map), under a name of letters, digits
  // and underscores, replacing the one it had: returns the source an <img src> or a decorator names
  // it by now (`generated:<name>/<n>`), which changes with each call so RmlUi loads it again.
  std::string setGeneratedImage(std::string_view name, assets::Image image);

  // The DS format: the game's screens go to the upper half and the menus to the lower one. Applies
  // on the next update().
  void setSplit(const ScreenSplit& split);
  // The screen that lives in the DS panel like a menu without being modal; empty for none.
  void setPanelHome(std::string_view name);
  // The touch controls' fan is open: the documents show the date (data-fan).
  void setTouchFan(bool open);

protected:
  explicit UiHudFeed(UiCore& core) : core_{core} {}

private:
  UiCore& core_;
};

} // namespace dwe::ui
