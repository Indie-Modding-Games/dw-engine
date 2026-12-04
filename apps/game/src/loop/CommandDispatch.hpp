#pragma once

#include <dwe/ui/ui.hpp>

#include "commands/SharedCommands.hpp"
#include "flow/PlayFlow.hpp"
#include "loop/FrameState.hpp"

namespace dwe::routing {
class CommandRouter;
} // namespace dwe::routing

namespace dwe::app {

class TitleFlow;

// The UI's commands of the frame, each to its one handler: the composition's command router, then
// its option router (behind the gate of the options the game's mode fixes), then with no game the
// title's developer menu. What none takes is logged as unhandled. A quit nothing in the game took
// ends the run (QuitOrder::App).
class CommandDispatch {
public:
  struct Deps {
    ui::Ui& ui;
    routing::CommandRouter& router;
    routing::CommandRouter& options;
    PlayFlow& flow;
    TitleFlow& title;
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

  [[nodiscard]] bool take(const ui::UiCommand& command);
  [[nodiscard]] bool refusesFixedOption(const ui::UiCommand& command);

  Deps deps_;
  FrameState& state_;
  AppExit exit_{state_};
};

} // namespace dwe::app
