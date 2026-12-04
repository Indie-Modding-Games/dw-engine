#pragma once

#include <dwe/script/script_vm.hpp>
#include <dwe/ui/ui.hpp>

#include <functional>
#include <vector>

#include "commands/SharedCommands.hpp"
#include "core/settings/DisplayApply.hpp"
#include "core/settings/SettingsApply.hpp"
#include "flow/TitleFlow.hpp"
#include "loop/FrameState.hpp"
#include "net/CoopLink.hpp"
#include "net/VersusLink.hpp"

namespace dwe::routing {
class CommandRouter;
} // namespace dwe::routing

namespace dwe::app {

// The UI's commands of the frame, each to the first part that takes it, in a fixed order: the
// composition's command router, in and out of a game, then the touch panel, the rooms, the addons,
// the options a game refuses, the documents' own toggles, the developer menu, the co-op game, the
// game, the game's options, the title's parts and last the window and the UI themselves. A quit
// nothing in the game took ends the run (QuitOrder::App).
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
    CoopLink& coop;
    SettingsApply& settings;
    TitleFlow& title;
    VersusLink& versus;
    DisplayApply& display;
    QuitController& quit;
  };

  CommandDispatch(const Deps& deps, FrameState& state);
  ~CommandDispatch();
  CommandDispatch(const CommandDispatch&) = delete;
  CommandDispatch& operator=(const CommandDispatch&) = delete;
  CommandDispatch(CommandDispatch&&) = delete;
  CommandDispatch& operator=(CommandDispatch&&) = delete;

  void dispatch();

private:
  class AppExit final : public QuitTarget {
  public:
    explicit AppExit(FrameState& state) : state_{&state} {}
    bool quit() override;

  private:
    FrameState* state_;
  };

  using Taker = std::function<bool(const ui::UiCommand&)>;

  void addGameTakers();
  void addTitleTakers();
  bool runDevMenuLine(const ui::UiCommand& command);

  Deps deps_;
  FrameState& state_;
  std::vector<Taker> takers_;
  AppExit exit_{state_};
};

} // namespace dwe::app
