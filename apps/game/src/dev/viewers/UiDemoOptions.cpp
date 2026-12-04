#include "UiDemoOptions.hpp"

#include <dwe/core/log.hpp>

#include "minimap_setting.hpp"

namespace dwe::app {

using contract::OptionId;
using contract::optionName;

void DemoOptionRoutes::minimap(const ui::UiValue& value) {
  ui_.setSetting(MinimapSetting, std::string{minimapModeOf(value)});
}

void DemoOptionRoutes::minimapSize(const std::string& size) {
  ui_.setSetting(optionName(OptionId::MinimapSize), size);
}

void DemoOptionRoutes::fullscreen(bool on) {
  if (auto changed = window_.setFullscreen(on); changed) {
    settings_.fullscreen = on;
  } else {
    core::logWarning("ui demo: {}", changed.error().message);
  }
  ui_.setSetting(optionName(OptionId::Fullscreen), settings_.fullscreen);
}

void DemoOptionRoutes::uiScale(double scale) {
  ui_.setScale(static_cast<float>(scale));
  settings_.uiScale = ui_.scale();
  ui_.setSetting(optionName(OptionId::UiScale), settings_.uiScale);
}

void DemoOptionRoutes::vsync() {
  // The device picks its present mode when it is created; the menu keeps showing the real one.
  core::logInfo("ui demo: vsync cannot change while running yet");
  ui_.setSetting(optionName(OptionId::Vsync), true);
}

} // namespace dwe::app
