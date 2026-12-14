#include "touch_hud/TouchLayoutController.hpp"

#include <cmath>
#include <utility>
#include <variant>

#include "ds_panel/ds_panel_names.hpp"

namespace dwe::app {

void TouchLayoutController::edit() {
  if (!deps_.hud.available() || deps_.hud.edit().active()) {
    return;
  }
  deps_.ui.hide(DsSettingsDocument);
  deps_.hud.edit().start();
  if (deps_.hud.edit().active()) {
    deps_.ui.show(TouchLayoutEditorDocument);
  }
}

void TouchLayoutController::resize(const ui::UiValue& steps) {
  if (const double* count = std::get_if<double>(&steps);
      count != nullptr && deps_.hud.edit().active()) {
    deps_.hud.edit().resize(static_cast<int>(std::lround(*count)));
  }
}

void TouchLayoutController::split() {
  if (deps_.hud.edit().active()) {
    deps_.hud.edit().split();
  }
}

void TouchLayoutController::reset() {
  if (deps_.hud.edit().active()) {
    deps_.hud.edit().reset();
  }
}

void TouchLayoutController::done() {
  deps_.ui.hide(TouchLayoutEditorDocument);
  if (auto text = deps_.hud.edit().finish()) {
    deps_.config.settings.app.touchLayout = std::move(*text);
    deps_.config.save();
  }
}

} // namespace dwe::app
