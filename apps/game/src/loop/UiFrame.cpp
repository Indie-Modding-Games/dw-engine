#include "loop/UiFrame.hpp"

#include <utility>

#include "core/console/ConsoleCommands.hpp"
#include "core/skins/UiAddonSetting.hpp"
#include "core/ui/UiShell.hpp"
#include "flow/GameStarts.hpp"
#include "flow/MovieFlow.hpp"
#include "platform/PlatformShell.hpp"
#include "platform/TouchControls.hpp"
#include "core/skins/UiAddonSetting.hpp"

namespace dwe::app {

UiFrame::UiFrame(const Deps& deps, FrameState& state)
    : deps_{deps}, state_{state}, bugReporter_{bugReportsFolder(deps.options), deps.logTail} {}

void UiFrame::update() {
  deps_.console.apply(deps_.ui, deps_.settings, deps_.flow);
  if (deps_.movies.update(state_.gameSeconds)) {
    deps_.starts.afterMovie();
  }
  report();
  ui::Ui& ui = deps_.ui.ui();
  bugReporter_.update(ui, state_.frameSeconds);
  deps_.ui.addons().update(state_.frameSeconds);
  // From the last frame's layout: the minimap hides under any window over it.
  minimapCover_.update(ui, state_.frameSeconds);
  if (deps_.options.tuning) {
    ui.reloadChanged();
  }
  TouchControls& touch = deps_.touch;
  touch.dsPanel.apply(ui, touch.hud.controls(), touch.hud.visible(), deps_.flow.playing());
  ui.update();
  // The skin's mouse cursor stays on top after RmlUi's hover and cursor pass.
  deps_.platform.reapplyColorCursor();
}

void UiFrame::report() {
  if (!std::exchange(state_.reportAsked, false)) {
    return;
  }
  if (const PlaySession* play = deps_.flow.playing()) {
    bugReporter_.report(*play, deps_.shell.renderer());
  } else {
    core::logInfo("bug report: only during a game");
  }
}

} // namespace dwe::app
