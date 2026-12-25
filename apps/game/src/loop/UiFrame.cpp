#include "loop/UiFrame.hpp"

#include <InputActionIds.hpp>
#include <InputState.hpp>

#include <utility>

#include "core/console/ConsoleCommands.hpp"
#include "core/settings/UserConfig.hpp"
#include "core/skins/UiAddonSetting.hpp"
#include "core/ui/UiShell.hpp"
#include "flow/GameStarts.hpp"
#include "flow/MovieFlow.hpp"
#include "net/CoopLink.hpp"
#include "platform/PlatformShell.hpp"
#include "platform/TouchControls.hpp"
#include "play/session/PlaySession.hpp"
#include "screenshot.hpp"

namespace dwe::app {

UiFrame::UiFrame(const Deps& deps, FrameState& state)
    : deps_{deps}, state_{state}, bugReporter_{bugReportsFolder(deps.options), deps.logTail},
      screenshots_{screenshotsFolder()}, streamEffects_{stream::streamFolder()} {}

void UiFrame::update() {
  deps_.console.apply(deps_.ui, deps_.settings, deps_.flow);
  if (deps_.movies.update(state_.gameSeconds)) {
    deps_.starts.afterMovie();
  }
  report();
  screenshot();
  ui::Ui& ui = deps_.ui.ui();
  bugReporter_.update(ui, state_.frameSeconds);
  screenshots_.update(ui, state_.frameSeconds);
  const PlaySession* const play = deps_.flow.playing();
  streamEffects_.update({.ui = ui,
                         .scripts = deps_.scripts,
                         .files = deps_.files,
                         .enabled = deps_.config.settings.tweaks.streamEffects.value_or(false),
                         .playing = play != nullptr,
                         .sharedWorld = deps_.coop.sharesWorld(),
                         .held = state_.tickHeld || (play != nullptr && play->localMenusOpen()),
                         .seconds = state_.frameSeconds});
  deps_.ui.addons().update(state_.frameSeconds);
  // From the last frame's layout: the minimap hides under any window over it.
  minimapCover_.update(ui, state_.frameSeconds);
  if (deps_.options.tuning) {
    ui.reloadChanged();
  }
  TouchControls& touch = deps_.touch;
  touch.dsPanel.apply(ui, touch.hud.controls(), touch.hud.visible(), deps_.flow.playing());
  updateWorldMap();
  ui.update();
  // The skin's mouse cursor stays on top after RmlUi's hover and cursor pass.
  deps_.platform.cursor().reapply();
}

void UiFrame::updateWorldMap() {
  PlaySession* play = deps_.flow.playing();
  if (play == nullptr) {
    return;
  }
  const DsPanel& panel = deps_.touch.dsPanel;
  const platform::PixelSize window = deps_.shell.window().pixelSize();
  const auto region = panel.gameRegion();
  const input::Vector2 push =
      deps_.input.vector(input::actions::MapPanLeft, input::actions::MapPanRight,
                         input::actions::MapPanUp, input::actions::MapPanDown);
  play->updateMap({.renderer = deps_.shell.renderer(),
                   .screen = region ? glm::vec2{region->width, region->height}
                                    : glm::vec2{window.width, window.height},
                   .top = region ? -static_cast<float>(panel.layout().panelTop) : 0.0F,
                   .push = {push.x, push.y},
                   .seconds = static_cast<float>(state_.frameSeconds)});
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

void UiFrame::screenshot() {
  if (!std::exchange(state_.screenshotAsked, false)) {
    return;
  }
  screenshots_.take(deps_.shell.renderer(), localNow());
}

} // namespace dwe::app
