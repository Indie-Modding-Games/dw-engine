#include "core/settings/SettingsApply.hpp"

#include "SessionFeatures.hpp"

namespace dwe::app {

SettingsApply::SettingsApply(const Deps& deps, const GraphicsOptions& startGraphics)
    : scene_{{.config = deps.config, .ui = deps.ui, .flow = deps.flow},
             deps.mouse,
             deps.sound,
             startGraphics},
      rules_{{.config = deps.config, .ui = deps.ui, .flow = deps.flow}},
      coop_{{.config = deps.config, .ui = deps.ui, .flow = deps.flow}, deps.lobby},
      uiToggles_{deps.ui, deps.config}, titleToggles_{deps.ui, deps.config} {}

void SettingsApply::publish(std::optional<bool> routeWalksWithMouse) {
  scene_.publish(routeWalksWithMouse);
  rules_.publish();
  coop_.publish();
}

core::Result<void> SettingsApply::addRoutes(routing::CommandRouter& options,
                                            SessionFeatures& session) {
  if (auto added = options.add(scene_); !added) {
    return added;
  }
  if (auto added = options.add(rules_); !added) {
    return added;
  }
  if (auto added = options.add(coop_); !added) {
    return added;
  }
  if (auto added = options.add(uiToggles_); !added) {
    return added;
  }
  return session.addIdleOptions(titleToggles_);
}

} // namespace dwe::app
