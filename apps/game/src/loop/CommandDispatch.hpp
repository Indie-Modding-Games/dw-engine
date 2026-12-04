#pragma once

#include <dwe/script/script_vm.hpp>
#include <dwe/ui/ui.hpp>

#include <functional>
#include <vector>

#include "core/settings/DisplayApply.hpp"
#include "core/settings/SettingsApply.hpp"
#include "flow/GameStarts.hpp"
#include "flow/TitleFlow.hpp"
#include "loop/FrameState.hpp"
#include "net/CoopLink.hpp"
#include "net/VersusLink.hpp"
#include "present/MenuFigures.hpp"

namespace dwe::routing {
class CommandRouter;
} // namespace dwe::routing

namespace dwe::app {

// The UI's commands of the frame, each to the first part that takes it, in a fixed order: the
// composition's command router, in and out of a game, then the touch panel, the rooms, the addons,
// the options a game refuses, the documents' own toggles, the developer menu, the opening's
// questions, the co-op game, the game, the game's options, the title's parts and last the window
// and the UI themselves.
class CommandDispatch {
public:
  struct Deps {
    ui::Ui& ui;
    routing::CommandRouter& router;
    input::InputState& input;
    script::ScriptVm& scripts;
    UserConfig& config;
    UiShell& uiShell;
    PlayFlow& flow;
    NewGameFlow& newGame;
    CoopLink& coop;
    SettingsApply& settings;
    TitleFlow& title;
    VersusLink& versus;
    GameStarts& starts;
    const MenuFigures& figures;
    DisplayApply& display;
  };

  CommandDispatch(const Deps& deps, FrameState& state);

  void dispatch();

private:
  using Taker = std::function<bool(const ui::UiCommand&)>;

  void addGameTakers();
  void addTitleTakers();
  bool runDevMenuLine(const ui::UiCommand& command);

  Deps deps_;
  FrameState& state_;
  std::vector<Taker> takers_;
};

} // namespace dwe::app
