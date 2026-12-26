#include "core/console/ConsoleCommands.hpp"

#include <utility>

#include "core/display/GraphicsChanger.hpp"
#include "core/settings/MapLayersOptions.hpp"
#include "core/settings/NeedBubbleOptions.hpp"
#include "core/skins/UiAddonSetting.hpp"

namespace dwe::app {

namespace {

void keepText(script::ScriptVm& scripts, std::string_view name, std::optional<std::string>& kept) {
  scripts.bindCommand(name, [&kept](std::string_view value) { kept = std::string{value}; });
}

} // namespace

void ConsoleCommands::bind(script::ScriptVm& scripts) {
  keepText(scripts, ui::TextFontSetting, textFont_);
  scripts.bindCommand(HdScenerySetting,
                      [this](std::string_view value) { hdScenery_ = value != "off"; });
  scripts.bindCommand(LivingMapsSetting,
                      [this](std::string_view value) { livingMaps_ = value != "off"; });
  scripts.bindCommand(CameraDepthSetting,
                      [this](std::string_view value) { cameraDepth_ = value != "off"; });
  for (const contract::OptionId option :
       {contract::OptionId::SceneryQuality, contract::OptionId::TextureFilter,
        contract::OptionId::RenderScale, contract::OptionId::GraphicsPreset}) {
    scripts.bindCommand(contract::optionName(option), [this, option](std::string_view value) {
      graphics_.push_back({.option = option, .value = std::string{value}});
    });
  }
  scripts.bindCommand(AntialiasingSetting, [this](std::string_view value) {
    graphics_.push_back(
        {.option = contract::OptionId::Antialiasing, .value = ui::UiValue{value != "off"}});
  });
  keepText(scripts, BattleSpeedSetting, battleSpeed_);
  keepText(scripts, UiAddonSetting, uiAddon_);
  keepText(scripts, ShopJobModeSetting, shopJobMode_);
  keepText(scripts, NeedBubbleStyleSetting, needBubbleStyle_);
  keepText(scripts, BattleSystemSetting, battleSystem_);
  keepText(scripts, ui::UiSkinSetting, uiSkin_);
}

void ConsoleCommands::applyUi(UiShell& ui) {
  if (uiSkin_) {
    ui.skin().change(*std::exchange(uiSkin_, std::nullopt));
  }
  if (uiAddon_) {
    ui.addons().changeUi(*std::exchange(uiAddon_, std::nullopt));
  }
  if (textFont_) {
    ui.textFont().change(*std::exchange(textFont_, std::nullopt));
  }
}

void ConsoleCommands::apply(UiShell& ui, SettingsApply& settings, PlayFlow& flow) {
  applyUi(ui);
  for (const GraphicsChange& change : std::exchange(graphics_, {})) {
    settings.graphics().change(change.option, change.value, ui.ui());
  }
  if (shopJobMode_) {
    settings.changeShopJobMode(*std::exchange(shopJobMode_, std::nullopt));
  }
  if (needBubbleStyle_) {
    settings.drawn().needBubble.change(ui::UiValue{*std::exchange(needBubbleStyle_, std::nullopt)});
  }
  if (const auto name = std::exchange(battleSystem_, std::nullopt)) {
    if (PlaySession* play = flow.playing()) {
      play->changeBattleSystem(*name);
    }
  }
  if (battleSpeed_) {
    settings.changeBattleSpeed(ui::UiValue{*std::exchange(battleSpeed_, std::nullopt)});
  }
  if (hdScenery_) {
    settings.changeHdScenery(ui::UiValue{*std::exchange(hdScenery_, std::nullopt)});
  }
  if (livingMaps_) {
    settings.drawn().mapLayers.changeLiving(ui::UiValue{*std::exchange(livingMaps_, std::nullopt)});
  }
  if (cameraDepth_) {
    settings.drawn().mapLayers.changeCameraDepth(
        ui::UiValue{*std::exchange(cameraDepth_, std::nullopt)});
  }
}

} // namespace dwe::app
