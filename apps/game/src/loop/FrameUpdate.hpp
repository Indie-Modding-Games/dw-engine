#pragma once

#include <dwe/render/screen_fade.hpp>

#include "flow/PlayFlow.hpp"
#include "loop/FrameState.hpp"

namespace dwe::app {

class Autotest;
class CoopLink;
class FrameClock;
class GameStarts;
class MovieFlow;
class NewGameFlow;
class PlatformShell;
class RemoteControl;
class SettingsApply;
class TitleScreen;
class UiShell;
class VersusLink;
class FrameStats;
struct SessionCommands;

class FrameUpdate {
public:
  struct Deps {
    PlatformShell& shell;
    bool launcherRun;
    UiShell& ui;
    render::ScreenFade& fade;
    PlayFlow& flow;
    TitleScreen& title;
    NewGameFlow& newGame;
    MovieFlow& movies;
    GameStarts& starts;
    CoopLink& coop;
    VersusLink& versus;
    SettingsApply& settings;
    SessionCommands& commands;
    FrameStats& frameStats;
    FrameClock& clock;
    Autotest* autotest;
    RemoteControl* control;
  };

  FrameUpdate(const Deps& deps, FrameState& state) : deps_{deps}, state_{state} {}

  void update();

private:
  void endGames();
  void updateGame();
  void updatePlay(PlaySession& play);

  Deps deps_;
  FrameState& state_;
};

} // namespace dwe::app
