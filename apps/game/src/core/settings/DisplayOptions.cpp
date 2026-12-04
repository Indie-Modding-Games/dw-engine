#include "core/settings/DisplayOptions.hpp"

#include <dwe/core/log.hpp>

namespace dwe::app {

DisplayOptions::DisplayOptions(UserConfig& config, PlatformShell& shell, UiShell& ui)
    : shell_{shell}, ui_{ui}, config_{config}, display_{config.settings, config.file},
      minimap_{config.settings, config.file} {}

void DisplayOptions::publish() {
  ui::Ui& ui = ui_.ui();
  const DisplayState& state = shell_.display();
  ui.setSetting(MinimapSetting, std::string{startMinimapMode(config_.settings.hud.minimap)});
  ui.setSetting(MinimapSizeSetting, std::string{config_.display.minimapSize});
  ui.setSetting(FullscreenSetting, state.fullscreen);
  ui.setSetting(UiScaleSetting, state.uiScale);
  ui.setSetting(VsyncSetting, state.vsync);
}

void DisplayOptions::language(const std::string& language) {
  ui_.language().change(language);
}

void DisplayOptions::minimap(const ui::UiValue& value) {
  ui_.ui().setSetting(MinimapSetting, std::string{minimap_.change(value)});
}

void DisplayOptions::minimapSize(const ui::UiValue& value) {
  ui_.ui().setSetting(MinimapSizeSetting, std::string{display_.changeMinimapSize(value)});
}

void DisplayOptions::fullscreen(bool on) {
  DisplayState& state = shell_.display();
  if (auto changed = shell_.window().setFullscreen(on); changed) {
    state.fullscreen = on;
    display_.keepFullscreen(state.fullscreen);
  } else {
    core::logWarning("game: {}", changed.error().message);
  }
  ui_.ui().setSetting(FullscreenSetting, state.fullscreen);
}

void DisplayOptions::uiScale(double scale) {
  ui::Ui& ui = ui_.ui();
  ui.setScale(static_cast<float>(scale));
  shell_.display().uiScale = ui.scale();
  display_.keepUiScale(ui.scale());
  ui.setSetting(UiScaleSetting, shell_.display().uiScale);
}

void DisplayOptions::textFont(const std::string& font) {
  ui_.textFont().change(font);
}

void DisplayOptions::uiSkin(const std::string& skin) {
  ui_.skin().change(skin);
}

void DisplayOptions::vsync(bool on) {
  DisplayState& state = shell_.display();
  state.vsync = on;
  shell_.device().setVsync(state.vsync);
  display_.keepVsync(state.vsync);
  core::logInfo("game: vsync {}", state.vsync ? "on" : "off");
  ui_.ui().setSetting(VsyncSetting, state.vsync);
}

} // namespace dwe::app
