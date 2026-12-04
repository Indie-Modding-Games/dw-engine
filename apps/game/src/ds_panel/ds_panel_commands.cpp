#include "ds_panel_commands.hpp"

#include <algorithm>
#include <array>

#include "../touch/touch_pad_tap.hpp"
#include "ds_panel_names.hpp"
#include "play/session/PlaySession.hpp"

namespace dwe::app {

namespace {

struct DsPanelCommand {
  std::string_view name;
  void (*run)(const DsPanelCommandContext& context);
};

void pressSelect(const DsPanelCommandContext& context) {
  context.ui.hide(DsSettingsDocument);
  touch::tapTouchPadButton(context.input, platform::GamepadButton::Back);
}

void openDevMenu(const DsPanelCommandContext& context) {
  if (context.play == nullptr || context.play->devMenuOpen()) {
    return;
  }
  context.ui.hide(DsSettingsDocument);
  context.play->toggleDevMenu();
}

constexpr std::array Commands{
    DsPanelCommand{.name = DsSelectCommand, .run = pressSelect},
    DsPanelCommand{.name = OpenDevMenuCommand, .run = openDevMenu},
};

} // namespace

bool handleDsPanelCommand(std::string_view name, const DsPanelCommandContext& context) {
  const auto command = std::ranges::find(Commands, name, &DsPanelCommand::name);
  if (command == Commands.end()) {
    return false;
  }
  command->run(context);
  return true;
}

} // namespace dwe::app
