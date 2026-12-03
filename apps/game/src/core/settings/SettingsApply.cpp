#include "core/settings/SettingsApply.hpp"

namespace dwe::app {

SettingsApply::SettingsApply(const Deps& deps, const GraphicsOptions& startGraphics)
    : scene_{{.config = deps.config, .ui = deps.ui, .flow = deps.flow},
             deps.mouse,
             deps.sound,
             startGraphics},
      rules_{{.config = deps.config, .ui = deps.ui, .flow = deps.flow}},
      coop_{{.config = deps.config, .ui = deps.ui, .flow = deps.flow}, deps.lobby} {}

void SettingsApply::publish(std::optional<bool> routeWalksWithMouse) {
  scene_.publish(routeWalksWithMouse);
  rules_.publish();
  coop_.publish();
}

bool SettingsApply::apply(const ui::UiCommand& command) {
  return scene_.apply(command) || rules_.apply(command) || coop_.apply(command);
}

} // namespace dwe::app
