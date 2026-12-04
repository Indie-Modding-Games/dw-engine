#pragma once

#include "platform/DeviceMotion.hpp"
#include "ds_panel/ds_panel.hpp"
#include "platform/DeviceMotion.hpp"
#include "touch/minimap_tap.hpp"
#include "touch_hud/icons/TouchHud.hpp"

namespace dwe::app {

// The touch screen's controls (apps/docs/modules/engine/input_touch.md): the touch HUD, the
// two-screen panel, the device's motion and the minimap's tap.
struct TouchControls {
  TouchControls(render::Renderer& renderer, const assets::VirtualFileSystem& files,
                const UserSettings& settings)
      : hud{renderer, files, settings} {}

  touch::TouchHud hud;
  DsPanel dsPanel;
  DeviceMotion motion;
  touch::MinimapTap minimapTap;
};

} // namespace dwe::app
