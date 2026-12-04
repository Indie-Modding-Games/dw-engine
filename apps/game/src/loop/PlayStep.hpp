#pragma once

#include <FeatureLifecycle.hpp>
#include <dwe/render/renderer.hpp>

#include "core/settings/SettingsApply.hpp"
#include "field/input/MouseSteering.hpp"
#include "loop/FrameState.hpp"
#include "platform/TouchControls.hpp"
#include "player_registry.hpp"
#include "run/RunTools.hpp"

namespace dwe::app {

class CoopLink;
class MenuTick;

// Each tick's game stage: this player's walk and buttons, the co-op game's moves around it and
// the game's own tick.
class PlayStep final : public modules::FeatureLifecycle {
public:
  struct Deps {
    Autotest* autotest;
    input::InputState& input;
    ui::Ui& ui;
    render::Renderer& renderer;
    PlayFlow& flow;
    PlayerRegistry& players;
    MouseSteering& mouse;
    SettingsApply& settings;
    TouchControls& touch;
    const MenuTick& menu;
    CoopLink& coop;
    RunTools& tools;
  };

  PlayStep(const Deps& deps, FrameState& state) : deps_{deps}, state_{state} {}

  void onTick(modules::TickPhase phase) override;

private:
  [[nodiscard]] PlayerCommands sample(PlaySession* play);
  void press(PlaySession& session);

  Deps deps_;
  FrameState& state_;
};

} // namespace dwe::app
