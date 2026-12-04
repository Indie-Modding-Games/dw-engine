#include "core/settings/SceneOptions.hpp"

#include <algorithm>
#include <string>

#include "field/input/MouseSteering.hpp"

namespace dwe::app {

SceneOptions::SceneOptions(const OptionContext& context, MouseSteering& mouse, audio::Audio& sound,
                           const GraphicsOptions& startGraphics)
    : context_{context}, mouse_{mouse},
      graphics_{context.config.settings, context.config.file, startGraphics},
      volumes_{context.config.settings, context.config.file, sound},
      hdScenery_{context.config.settings, context.config.file},
      walkControl_{context.config.settings, context.config.file},
      chibiMode_{context.config.settings, context.config.file} {}

void SceneOptions::publish(std::optional<bool> routeWalksWithMouse) {
  ui::Ui& ui = context_.ui;
  const UserSettings& settings = context_.config.settings;
  graphics_.publish(ui);
  volumes_.publish(ui);
  ui.setSetting(ChibiStyleSetting, std::string{chibiModeName(chibiMode_.mode())});
  if (routeWalksWithMouse) {
    walkControl_.use(*routeWalksWithMouse ? WalkControl::Mouse : WalkControl::Keys, nullptr);
  }
  ui.setSetting(WalkControlSetting, std::string{walkControlName(walkControl_.control())});
  ui.setSetting(WeatherSetting, settings.weather.value_or(settings.weatherDefault));
  ui.setSetting(SeasonsSetting, settings.seasons.value_or(true));
  ui.setSetting(HdScenerySetting, hdScenery_.on());
}

bool SceneOptions::apply(const ui::UiCommand& command) {
  if (command.name == ChibiStyleSetting) {
    const ChibiMode mode = chibiMode_.change(command.value);
    if (PlaySession* play = context_.flow.playing()) {
      play->scene().setChibiMode(mode);
    }
    context_.ui.setSetting(ChibiStyleSetting, std::string{chibiModeName(mode)});
    return true;
  }
  if (graphics_.handle(command, context_.ui) || volumes_.handle(command, context_.ui)) {
    return true;
  }
  return runRoute(*this, routes(), command);
}

const std::vector<SceneOptions::Route>& SceneOptions::routes() {
  static const std::vector<Route> table{
      {contract::OptionId::HdScenery, &SceneOptions::changeHdScenery},
      {contract::OptionId::WalkControl, &SceneOptions::walkControlOption},
      {contract::OptionId::Weather, &SceneOptions::weather},
      {contract::OptionId::Seasons, &SceneOptions::seasons},
  };
  return table;
}

void SceneOptions::changeHdScenery(const ui::UiValue& value) {
  const bool on = hdScenery_.change(value);
  if (PlaySession* play = context_.flow.playing()) {
    play->scene().setHdScenery(on);
  }
  context_.ui.setSetting(HdScenerySetting, on);
}

void SceneOptions::walkControlOption(const ui::UiValue& value) {
  PlaySession* play = context_.flow.playing();
  walkControl_.change(value, play != nullptr ? &play->scene().field() : nullptr);
  context_.ui.setSetting(WalkControlSetting, std::string{walkControlName(walkControl_.control())});
  mouse_.release();
}

void SceneOptions::weather(const ui::UiValue& value) {
  UserSettings& settings = context_.config.settings;
  if (const bool* shown = std::get_if<bool>(&value)) {
    settings.weather = *shown;
    graphics_.release(GraphicsKnob::Weather);
    context_.keep([&](PlaySession& play) { play.scene().setWeatherEnabled(*shown); });
  }
  context_.ui.setSetting(WeatherSetting, settings.weather.value_or(settings.weatherDefault));
}

void SceneOptions::seasons(const ui::UiValue& value) {
  if (const bool* shown = std::get_if<bool>(&value)) {
    context_.config.settings.seasons = *shown;
    context_.keep([&](PlaySession& play) { play.scene().setSeasonsEnabled(*shown); });
  }
  context_.ui.setSetting(SeasonsSetting, context_.config.settings.seasons.value_or(true));
}

} // namespace dwe::app
