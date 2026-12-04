#pragma once

#include <FeatureLifecycle.hpp>
#include <dwe/input/touch/report_chord/report_chord.hpp>
#include <dwe/platform/events.hpp>

#include <vector>

#include "flow/PlayFlow.hpp"
#include "loop/FrameState.hpp"
#include "pause_box.hpp"

namespace dwe::debug {
class DebugUi;
}

namespace dwe::modules {
class ScreenStack;
}

namespace dwe::app {

class CoopLink;
class MapOverlay;
class MenuSounds;
class MovieFlow;
class NewGameFlow;
class RemoteControl;
class TitleFlow;
struct Options;
struct UserConfig;

// Each tick's first stage: the route's and the control channel's keys, the developer tools, the
// game menu, the pause, the UI's own tick, and the movie or the opening's questions when one takes
// the tick.
class MenuTick final : public modules::FeatureLifecycle {
public:
  struct Deps {
    Autotest* autotest;
    RemoteControl* control;
    input::InputState& input;
    ui::Ui& ui;
    debug::DebugUi& debugUi;
    const UserConfig& config;
    const Options& options;
    PlayFlow& flow;
    TitleFlow& title;
    MapOverlay& overlay;
    MenuSounds& menuSounds;
    CoopLink& coop;
    modules::ScreenStack& screens;
    MovieFlow& movies;
    NewGameFlow& newGame;
  };

  MenuTick(const Deps& deps, FrameState& state) : deps_{deps}, state_{state} {}

  void onTick(modules::TickPhase phase) override;
  [[nodiscard]] const PauseBox& pauseBox() const { return pauseBox_; }

private:
  struct MenuState {
    bool held = false;
    bool shut = false;
    bool fadeProtected = false;
    bool settingsAsked = false;
    bool chordStart = false;
    bool coopShared = false;
  };

  void feedRoute();
  void devTools();
  [[nodiscard]] MenuState menuState();
  // Start's pause; true when it holds the world this tick.
  [[nodiscard]] bool pause(const MenuState& menu);
  void openMenus(const MenuState& menu);

  Deps deps_;
  FrameState& state_;
  // Select and Start held together ask for a bug report on a gamepad or the touch controls
  // (apps/docs/modules/engine/input_touch.md, «The bug report gesture»).
  input::touch::ReportChord reportChord_;
  PauseBox pauseBox_;
  std::vector<platform::KeyChanged> controlKeys_;
};

} // namespace dwe::app
