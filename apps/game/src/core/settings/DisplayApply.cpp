#include "core/settings/DisplayApply.hpp"

#include <CommandId.hpp>
#include <dwe/core/log.hpp>
#include <dwe/core/message.hpp>

#include <format>

#include "core/ui/UiValueText.hpp"
#include "messages.hpp"
#include "core/skins/UiSkinSetting.hpp"

namespace dwe::app {

DisplayApply::DisplayApply(UserConfig& config, PlatformShell& shell, UiShell& ui)
    : shell_{shell}, ui_{ui}, config_{config}, display_{config.settings, config.file},
      minimap_{config.settings, config.file} {}

void DisplayApply::publish() {
  ui::Ui& ui = ui_.ui();
  const DisplayState& state = shell_.display();
  ui.setSetting(MinimapSetting, std::string{startMinimapMode(config_.settings.minimap)});
  ui.setSetting(MinimapSizeSetting, std::string{config_.display.minimapSize});
  ui.setSetting(FullscreenSetting, state.fullscreen);
  ui.setSetting(UiScaleSetting, state.uiScale);
  ui.setSetting(VsyncSetting, state.vsync);
}

void DisplayApply::previewSkin(const ui::UiValue& skin) {
  core::logInfo("game: command {} = {}", contract::commandName(contract::CommandId::UiSkinPreview),
                uiValueText(skin));
  if (const std::string* id = std::get_if<std::string>(&skin)) {
    static_cast<void>(ui_.skin().preview(*id));
  }
}

bool DisplayApply::pressMenu() {
  core::logInfo("game: command {} = {}", contract::commandName(contract::CommandId::OpenMenu),
                uiValueText({}));
  ui_.ui().show(MenuDocument, true);
  return true;
}

void DisplayApply::apply(const ui::UiCommand& command) {
  ui::Ui& ui = ui_.ui();
  core::logInfo("game: command {} = {}", command.name, uiValueText(command.value));
  const std::string* text = std::get_if<std::string>(&command.value);
  const bool* flag = std::get_if<bool>(&command.value);
  const double* number = std::get_if<double>(&command.value);
  if (command.name == LanguageCommand && text != nullptr) {
    ui_.language().change(*text);
  } else if (command.name == MinimapSetting || command.name == LegacyMinimapVisibleSetting) {
    ui.setSetting(MinimapSetting, std::string{minimap_.change(command.value)});
  } else if (command.name == MinimapSizeSetting) {
    ui.setSetting(MinimapSizeSetting, std::string{display_.changeMinimapSize(command.value)});
  } else if (command.name == FullscreenSetting && flag != nullptr) {
    fullscreen(*flag);
  } else if (command.name == UiScaleSetting && number != nullptr) {
    uiScale(*number);
  } else if (command.name == ui::TextFontSetting && text != nullptr) {
    ui_.textFont().change(*text);
  } else if (command.name == ui::UiSkinSetting && text != nullptr) {
    ui_.skin().change(*text);
  } else if (command.name == VsyncSetting && flag != nullptr) {
    vsync(*flag);
  } else {
    core::logWarning("{}", core::formatMessage(messages::UiCommandUnhandled, command.name,
                                               uiValueText(command.value)));
  }
}

void DisplayApply::fullscreen(bool on) {
  DisplayState& state = shell_.display();
  if (auto changed = shell_.window().setFullscreen(on); changed) {
    state.fullscreen = on;
    display_.keepFullscreen(state.fullscreen);
  } else {
    core::logWarning("game: {}", changed.error().message);
  }
  ui_.ui().setSetting(FullscreenSetting, state.fullscreen);
}

void DisplayApply::uiScale(double scale) {
  ui::Ui& ui = ui_.ui();
  ui.setScale(static_cast<float>(scale));
  shell_.display().uiScale = ui.scale();
  display_.keepUiScale(ui.scale());
  ui.setSetting(UiScaleSetting, shell_.display().uiScale);
}

void DisplayApply::vsync(bool on) {
  DisplayState& state = shell_.display();
  state.vsync = on;
  shell_.device().setVsync(state.vsync);
  display_.keepVsync(state.vsync);
  core::logInfo("game: vsync {}", state.vsync ? "on" : "off");
  ui_.ui().setSetting(VsyncSetting, state.vsync);
}

} // namespace dwe::app
