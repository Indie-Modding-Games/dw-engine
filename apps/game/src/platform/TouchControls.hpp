#pragma once

#include "ds_panel/ds_panel.hpp"
#include "platform/DeviceMotion.hpp"
#include "platform/SafeArea.hpp"
#include "touch/minimap_tap.hpp"
#include "touch_hud/icons/TouchHud.hpp"

namespace dwe::app {

// The touch screen's controls (apps/docs/modules/engine/input_touch.md): the touch HUD, the
// two-screen panel, the part of the window nothing covers, the device's motion and the minimap's
// tap.
struct TouchControls {
  TouchControls(render::Renderer& renderer, const assets::VirtualFileSystem& files,
                const UserSettings& settings)
      : hud{renderer, files, settings} {}

  touch::TouchHud hud;
  DsPanel dsPanel;
  SafeArea safeArea;
  DeviceMotion motion;
  touch::MinimapTap minimapTap;
};

} // namespace dwe::app
