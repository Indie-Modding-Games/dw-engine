#include "loop/CommandDispatch.hpp"

#include <CommandId.hpp>
#include <CommandRouter.hpp>
#include <dwe/core/log.hpp>
#include <dwe/core/message.hpp>

#include "core/ui/Messages.hpp"
#include "flow/TitleFlow.hpp"
#include "play/session/PlaySession.hpp"

namespace dwe::app {

CommandDispatch::CommandDispatch(const Deps& deps, FrameState& state) : deps_{deps}, state_{state} {
  deps_.quit.targets().add(exit_, QuitOrder::App);
}

CommandDispatch::~CommandDispatch() {
  deps_.quit.targets().remove(exit_);
}

bool CommandDispatch::AppExit::quit() {
  core::logInfo("game: command {}", contract::commandName(contract::CommandId::Quit));
  state_->running = false;
  return true;
}

bool CommandDispatch::refusesFixedOption(const ui::UiCommand& command) {
  PlaySession* play = deps_.flow.playing();
  return play != nullptr && play->refusesFixedOption(command);
}

bool CommandDispatch::take(const ui::UiCommand& command) {
  if (deps_.router.route(command) || refusesFixedOption(command)) {
    return true;
  }
  if (const routing::RouteOutcome option = deps_.options.dispatch(command);
      option == routing::RouteOutcome::Handled || option == routing::RouteOutcome::Held) {
    return true;
  }
  return deps_.flow.playing() == nullptr && deps_.title.routeDevMenu(command);
}

void CommandDispatch::dispatch() {
  for (const ui::UiCommand& command : deps_.ui.takeCommands()) {
    if (!take(command)) {
      core::logWarning("{}", core::formatMessage(messages::UiCommandUnhandled, command.name,
                                                 ui::valueText(command.value)));
    }
  }
}

} // namespace dwe::app
