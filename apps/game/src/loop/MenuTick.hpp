#pragma once

#include <DeviceKind.hpp>
#include <FeatureLifecycle.hpp>
#include <PlatformEvents.hpp>
#include <ReportChord.hpp>

#include <optional>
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

class CardDeckScreen;
class CardDuelScreen;
class ControlsController;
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
    const CardDuelScreen* cardDuel;
    const CardDeckScreen* cardDeck;
    ControlsController& controls;
  };

  MenuTick(const Deps& deps, FrameState& state) : deps_{deps}, state_{state} {}

  void onTick(modules::TickPhase phase) override;
  [[nodiscard]] const PauseBox& pauseBox() const { return pauseBox_; }

private:
  struct MenuState {
    bool held = false;
    bool shut = false;
    bool fadeProtected = false;
    // The options could open now, and `settings` was pressed; settingsAsked is both.
    bool optionsOpen = false;
    bool settingsPressed = false;
    bool settingsAsked = false;
    bool chordStart = false;
    bool coopShared = false;
  };

  void feedRoute();
  void devTools();
  [[nodiscard]] MenuState menuState();
  // Start's pause; true when it holds the world this tick.
  [[nodiscard]] bool pause(const MenuState& menu);
  void showPauseBox(bool optionsOpen);
  [[nodiscard]] ui::MenuDirections menuDirections() const;
  void openMenus(const MenuState& menu);

  Deps deps_;
  FrameState& state_;
  // Select and Start held together ask for a bug report on a gamepad or the touch controls
  // (docs/modules/engine/input_touch.md, «The bug report gesture»).
  input::touch::ReportChord reportChord_;
  PauseBox pauseBox_;
  // The device the pause box's hint names: the UI does not tick while the pause holds the world.
  std::optional<input::DeviceKind> pauseDevice_;
  std::vector<platform::KeyChanged> controlKeys_;
};

} // namespace dwe::app
