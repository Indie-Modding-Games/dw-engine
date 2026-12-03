#pragma once

#include <dwe/assets/virtual_file_system.hpp>
#include <dwe/input/touch/controls/touch_controls.hpp>
#include <dwe/platform/events.hpp>
#include <dwe/render/renderer.hpp>
#include <dwe/ui/ui.hpp>

#include <array>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "core/settings/UserSettings.hpp"
#include "touch/touch_controls_drawer.hpp"
#include "touch/touch_frame.hpp"
#include "touch/touch_icon_catalog.hpp"

// The platform's raw event, as dwe/platform/platform.hpp declares it.
union SDL_Event;

namespace dwe::app::touch {

// A phone's or tablet's own buttons, drawn over the UI and read as a gamepad
// (apps/docs/architecture/ controls.md, «Touch controls»): only on Android, and hidden while a real
// gamepad is connected.
class TouchHud {
public:
  TouchHud(render::Renderer& renderer, const assets::VirtualFileSystem& files,
           const UserSettings& settings);
  TouchHud(const TouchHud&) = delete;
  TouchHud& operator=(const TouchHud&) = delete;
  TouchHud(TouchHud&&) = delete;
  TouchHud& operator=(TouchHud&&) = delete;

  [[nodiscard]] bool available() const { return drawer_.has_value(); }
  [[nodiscard]] bool visible() const { return drawer_ && drawer_->visible(); }
  [[nodiscard]] input::touch::TouchControls& controls() { return controls_; }

  // Before the platform's events.
  void prepare(const TouchFrameStart& frame);
  // A raw event of the platform; only fingers on shown buttons count.
  void handleRaw(const SDL_Event& raw, std::vector<platform::Event>& events);
  // After the platform's events: what the buttons show and what they asked for.
  void update(const TouchFrame& frame);
  // What covers the whole window: the DS panel's ground, the UI (not over a movie) and the
  // buttons.
  [[nodiscard]] std::span<render::Drawer* const> screenLayers(render::Drawer& ui, bool movie);

private:
  input::touch::TouchControls controls_;
  std::optional<TouchControlsDrawer> drawer_;
  std::optional<TouchControlsDrawer> dsFrameDrawer_;
  std::optional<TouchIconCatalog> icons_;
  std::string iconsSkin_;
  bool announced_ = false;
  std::optional<double> batteryCheckedAt_;
  std::array<render::Drawer*, 3> layers_{};
};

} // namespace dwe::app::touch
