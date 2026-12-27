#pragma once

#include <ScreenFade.hpp>

#include "flow/PlayFlow.hpp"
#include "loop/FrameState.hpp"
#include "play/PlayEvents.hpp"

namespace dwe::app {

class Autotest;
class CardDuelScreen;
struct CardTableSound;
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
    const CardDuelScreen& cardDuel;
    CardTableSound& tableSound;
    SessionCommands& commands;
    FrameStats& frameStats;
    FrameClock& clock;
    Autotest* autotest;
    RemoteControl* control;
    modules::EventBus& events;
  };

  FrameUpdate(const Deps& deps, FrameState& state);
  ~FrameUpdate();
  FrameUpdate(const FrameUpdate&) = delete;
  FrameUpdate& operator=(const FrameUpdate&) = delete;
  FrameUpdate(FrameUpdate&&) = delete;
  FrameUpdate& operator=(FrameUpdate&&) = delete;

  void update();
  // The game's exit the player chose, kept until the next update ends the game.
  void onEvent(const GameExitChosen& event);
  void onEvent(const GameEnded& /*event*/) { ended_ = true; }

private:
  void endGames();
  void updateGame();
  void updatePlay(PlaySession& play);

  // The exits chosen since the last update (GameExitChosen).
  struct Exits {
    bool toTitle = false;
    bool quit = false;
  };

  Deps deps_;
  FrameState& state_;
  // Routine 53 ended the game (GameEnded), read after the play's update drains the bus.
  bool ended_ = false;
  Exits exits_;
};

} // namespace dwe::app
