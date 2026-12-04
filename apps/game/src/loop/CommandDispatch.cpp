#include "loop/CommandDispatch.hpp"

#include <CommandRouter.hpp>
#include <dwe/core/log.hpp>

#include <algorithm>

#include "dev_tools.hpp"
#include "ds_panel/ds_panel_commands.hpp"
#include "play_session.hpp"
#include "title_options.hpp"

namespace dwe::app {

CommandDispatch::CommandDispatch(const Deps& deps, FrameState& state) : deps_{deps}, state_{state} {
  takers_.emplace_back(
      [this](const ui::UiCommand& command) { return deps_.router.route(command); });
  takers_.emplace_back([this](const ui::UiCommand& command) {
    return handleDsPanelCommand(
        command.name, {.ui = deps_.ui, .input = deps_.input, .play = deps_.flow.playing()});
  });
  takers_.emplace_back(
      [this](const ui::UiCommand& command) { return deps_.coop.rooms().handle(command); });
  takers_.emplace_back(
      [this](const ui::UiCommand& command) { return deps_.uiShell.addons().handle(command); });
  takers_.emplace_back([this](const ui::UiCommand& command) {
    PlaySession* play = deps_.flow.playing();
    return play != nullptr && play->refusesFixedOption(command);
  });
  // The options the documents apply by themselves: shop extras, art fixes, widescreen pictures
  // (the movies read it as each starts), developer tools.
  takers_.emplace_back([this](const ui::UiCommand& command) {
    return changeUiToggle(command, deps_.ui, deps_.config.settings, deps_.config.file);
  });
  takers_.emplace_back([this](const ui::UiCommand& command) { return runDevMenuLine(command); });
  addGameTakers();
  addTitleTakers();
}

void CommandDispatch::addGameTakers() {
  // The opening's questions and naming take the UI API's story commands.
  takers_.emplace_back([this](const ui::UiCommand& command) {
    NewGameInterview* interview = deps_.newGame.interview();
    return interview != nullptr && interview->handle(command);
  });
  takers_.emplace_back(
      [this](const ui::UiCommand& command) { return deps_.coop.playSync().handle(command); });
  takers_.emplace_back([this](const ui::UiCommand& command) {
    PlaySession* play = deps_.flow.playing();
    return play != nullptr && play->handle(command);
  });
  takers_.emplace_back(
      [this](const ui::UiCommand& command) { return deps_.settings.apply(command); });
}

void CommandDispatch::addTitleTakers() {
  takers_.emplace_back([this](const ui::UiCommand& command) {
    return deps_.flow.playing() == nullptr && deps_.title.devMenu().handle(command);
  });
  // With no game the options page's rows that only a game applies are kept for the next one.
  takers_.emplace_back([this](const ui::UiCommand& command) {
    return deps_.flow.playing() == nullptr &&
           changeGameToggle(command, deps_.ui, deps_.config.settings, deps_.config.file);
  });
  takers_.emplace_back(
      [this](const ui::UiCommand& command) { return deps_.versus.handle(command); });
  takers_.emplace_back([this](const ui::UiCommand& command) {
    return deps_.flow.playing() == nullptr &&
           deps_.title.handle(command, deps_.coop, deps_.starts, deps_.figures.saveFigureLoaded());
  });
}

bool CommandDispatch::runDevMenuLine(const ui::UiCommand& command) {
  if (command.name != DevMenuRunCommand) {
    return false;
  }
  // The developer menu's console line, only while that menu is open over a game and only the
  // commands the menu offers.
  const std::string* line = std::get_if<std::string>(&command.value);
  const PlaySession* play = deps_.flow.playing();
  if (line == nullptr || play == nullptr || !play->devMenuOpen() || !devMenuLineAllowed(*line)) {
    core::logWarning("game: developer menu: refused {}",
                     line != nullptr ? *line : std::string{"?"});
  } else if (auto ran = deps_.scripts.runString(*line, "dev_menu"); !ran) {
    core::logWarning("game: developer menu: {}", ran.error().message);
  } else {
    core::logInfo("game: developer menu: {}", *line);
  }
  return true;
}

void CommandDispatch::dispatch() {
  for (const ui::UiCommand& command : deps_.ui.takeCommands()) {
    if (std::ranges::any_of(takers_, [&command](const Taker& take) { return take(command); })) {
      continue;
    }
    state_.running = deps_.display.apply(command) && state_.running;
  }
}

} // namespace dwe::app
