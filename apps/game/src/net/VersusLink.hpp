#pragma once

#include <dwe/platform/platform.hpp>

#include <memory>

#include "core/settings/UserConfig.hpp"
#include "flow/PlayFlow.hpp"
#include "core/display/GraphicsOptions.hpp"
#include "title_screen.hpp"
#include "versus/VersusFeature.hpp"
#include "versus_screen.hpp"

namespace dwe::app {

class CoopLink;

// "Online versus" from the title's menu (versus_screen.hpp): no game behind it. Its tick, its
// commands and its arena while no game is played.
class VersusLink {
public:
  struct Deps {
    const platform::Platform& platform;
    UserConfig& config;
    PlayFlow& flow;
    TitleScreen& title;
    CoopLink& coop;
  };

  VersusLink(const Deps& deps, std::unique_ptr<VersusFeature> feature)
      : deps_{deps}, feature_{std::move(feature)} {}

  [[nodiscard]] VersusScreen& screen() { return feature_->screen(); }
  void tick(const input::InputState& input);
  bool handle(const ui::UiCommand& command);
  void update(double gameSeconds, float drawAlpha, const GraphicsOptions& graphics);
  [[nodiscard]] bool takesText();

private:
  Deps deps_;
  std::unique_ptr<VersusFeature> feature_;
};

} // namespace dwe::app
