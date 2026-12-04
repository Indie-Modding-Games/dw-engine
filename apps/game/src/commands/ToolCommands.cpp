#include "commands/ToolCommands.hpp"

#include <dwe/core/log.hpp>

#include <string>

#include "core/ui/UiShell.hpp"
#include "dev_tools.hpp"
#include "ds_panel/ds_panel_commands.hpp"
#include "play_session.hpp"

namespace dwe::app {

void DsPanelController::run(contract::CommandId id) {
  static_cast<void>(
      handleDsPanelCommand(contract::commandName(id),
                           {.ui = deps_.ui, .input = deps_.input, .play = deps_.flow.playing()}));
}

void DevMenuLineController::run(const ui::UiValue& value) {
  const std::string* line = std::get_if<std::string>(&value);
  const PlaySession* play = deps_.flow.playing();
  if (line == nullptr || play == nullptr || !play->devMenuOpen() || !devMenuLineAllowed(*line)) {
    core::logWarning("game: developer menu: refused {}",
                     line != nullptr ? *line : std::string{"?"});
  } else if (auto ran = deps_.scripts.runString(*line, "dev_menu"); !ran) {
    core::logWarning("game: developer menu: {}", ran.error().message);
  } else {
    core::logInfo("game: developer menu: {}", *line);
  }
}

void UiAddonReloadController::reload() {
  const ui::UiCommand command{
      .name = std::string{contract::commandName(contract::CommandId::UiAddonReload)}, .value = {}};
  static_cast<void>(ui_->addons().handle(command));
}

core::Result<void> ToolCommands::addRoutes(routing::CommandRouter& router) {
  if (auto added = router.add(dsPanel); !added) {
    return added;
  }
  if (auto added = router.add(devMenuLine); !added) {
    return added;
  }
  return router.add(addonReload);
}

} // namespace dwe::app
