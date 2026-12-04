#pragma once

#include <dwe/platform/platform.hpp>

#include <memory>
#include <string>
#include <string_view>

#include "core/display/GraphicsOptions.hpp"
#include "core/settings/UserConfig.hpp"
#include "flow/PlayFlow.hpp"
#include "flow/title/TitleScreen.hpp"
#include "routes/CommandPort.hpp"
#include "routes/CommandValues.hpp"
#include "versus/VersusFeature.hpp"
#include "versus/match/VersusScreen.hpp"

namespace dwe::app {

class CoopLink;

// "Online versus" from the title's menu (versus_screen.hpp): no game behind it. Its tick, its
// commands and its arena while no game is played.
class VersusLink final : public CommandPort {
public:
  static constexpr std::string_view Name = "versus_link";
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
  // versus opens the screens and versus_action (the document's every action) plays on them, while
  // no game plays.
  static constexpr auto routes() {
    using contract::CommandId;
    using routing::when;
    return routing::commands(
        routing::on<CommandId::Versus>(&VersusLink::open, when<&VersusLink::onTitle>),
        routing::on<CommandId::VersusAction>(&VersusLink::play, when<&VersusLink::versusOpen>,
                                             routing::as<TextValue>));
  }
  [[nodiscard]] bool takes(contract::CommandId id) const override;
  void act(contract::CommandId id, const ui::UiValue& value) override;
  void open();
  void play(const std::string& action);
  [[nodiscard]] bool onTitle() const;
  [[nodiscard]] bool versusOpen() const;
  void update(double gameSeconds, float drawAlpha, const GraphicsOptions& graphics);
  [[nodiscard]] bool takesText();

private:
  Deps deps_;
  std::unique_ptr<VersusFeature> feature_;
};

} // namespace dwe::app
