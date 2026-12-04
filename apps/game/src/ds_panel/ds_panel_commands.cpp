#include "ds_panel_commands.hpp"

#include "../touch/touch_pad_tap.hpp"
#include "ds_panel_names.hpp"
#include "play/session/PlaySession.hpp"

namespace dwe::app {

void pressDsSelect(const DsPanelCommandContext& context) {
  context.ui.hide(DsSettingsDocument);
  touch::tapTouchPadButton(context.input, platform::GamepadButton::Back);
}

void openDevMenuFromDsPanel(const DsPanelCommandContext& context) {
  if (context.play == nullptr || context.play->devMenuOpen()) {
    return;
  }
  context.ui.hide(DsSettingsDocument);
  context.play->toggleDevMenu();
}

} // namespace dwe::app
