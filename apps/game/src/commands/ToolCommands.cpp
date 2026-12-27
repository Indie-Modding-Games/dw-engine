#include "commands/ToolCommands.hpp"

#include <CoreLog.hpp>

#include <string>

#include "core/ui/UiShell.hpp"
#include "dev_tools.hpp"
#include "ds_panel/ds_panel_commands.hpp"
#include "flow/PlayFlow.hpp"
#include "play/session/PlaySession.hpp"

namespace dwe::app {

DsPanelCommandContext DsPanelController::context() const {
  return {.ui = deps_.ui, .input = deps_.input, .play = deps_.flow.playing()};
}

void DsPanelController::select() {
  pressDsSelect(context());
}

void DsPanelController::openDevMenu() {
  openDevMenuFromDsPanel(context());
}

void DevMenuLineController::run(const ui::UiValue& value) {
  const std::string* line = std::get_if<std::string>(&value);
  PlaySession* play = deps_.flow.playing();
  if (line == nullptr || play == nullptr || !play->devMenuOpen() || !devMenuLineAllowed(*line)) {
    core::logWarning("game: developer menu: refused {}",
                     line != nullptr ? *line : std::string{"?"});
  } else if (auto ran = deps_.scripts.runString(*line, "dev_menu"); !ran) {
    core::logWarning("game: developer menu: {}", ran.error().message);
  } else {
    play->devMenuLineSent();
    core::logInfo("game: developer menu: {}", *line);
  }
}

void UiAddonReloadController::reload() {
  ui_->addons().reload();
}

core::Result<void> ToolCommands::addRoutes(routing::CommandRouter& router) {
  if (auto added = router.add(dsPanel); !added) {
    return added;
  }
  if (auto added = router.add(devMenuLine); !added) {
    return added;
  }
  if (auto added = router.add(addonReload); !added) {
    return added;
  }
  if (auto added = router.add(touchLayout); !added) {
    return added;
  }
  if (auto added = router.add(tamerLook); !added) {
    return added;
  }
  return router.add(controls);
}

} // namespace dwe::app
