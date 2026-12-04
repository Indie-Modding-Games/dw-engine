#pragma once

#include <dwe/platform/platform.hpp>

#include <memory>

#include "core/display/GraphicsOptions.hpp"
#include "core/settings/UserConfig.hpp"
#include "flow/PlayFlow.hpp"
#include "flow/title/TitleScreen.hpp"
#include "routes/CommandPort.hpp"
#include "versus/VersusFeature.hpp"
#include "versus/match/VersusScreen.hpp"

namespace dwe::app {

class CoopLink;

// "Online versus" from the title's menu (versus_screen.hpp): no game behind it. Its tick, its
// commands and its arena while no game is played.
class VersusLink final : public CommandPort {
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
  // versus opens the screens and versus_action plays on them, while no game plays.
  [[nodiscard]] bool takes(contract::CommandId id) const override;
  void act(contract::CommandId id, const ui::UiValue& value) override {
    static_cast<void>(handle(commandOf(id, value)));
  }
  void update(double gameSeconds, float drawAlpha, const GraphicsOptions& graphics);
  [[nodiscard]] bool takesText();

private:
  Deps deps_;
  std::unique_ptr<VersusFeature> feature_;
};

} // namespace dwe::app
