#include "flow/TitleFlow.hpp"

#include <dwe/core/log.hpp>
#include <dwe/platform/window.hpp>

#include <algorithm>

#include "autotest/Autotest.hpp"
#include "core/skins/UiSkinSetting.hpp"
#include "flow/GameStarts.hpp"
#include "net/CoopLink.hpp"
#include "save_indicator.hpp"

namespace dwe::app {

TitleFlow::TitleFlow(const Deps& deps)
    : deps_{deps}, title_{deps.files, deps.options, deps.autotest == nullptr, deps.ui, deps.modes},
      devMenu_{deps.ui} {
  if (auto added = devMenu_.addRoutes(devMenuRoutes_); !added) {
    core::logError("title: {}", added.error().message);
  }
  const Autotest* autotest = deps.autotest;
  // A new game asks its rules (an addition); an autotest only when its route asks.
  title_.setAsksRules(autotest == nullptr || autotest->asksNewGameRules());
  title_.setAsksRandomizer(autotest == nullptr || autotest->asksNewGameRandomizer());
  title_.setClipboard([] { return platform::Window::clipboardText(); });
  // A boot asks the UI skin after the language box (an addition) until the player has chosen one;
  // an autotest only when its route asks, and a run with no settings to keep it in (the control
  // channel's) never.
  title_.setAsksSkin(autotest != nullptr
                         ? autotest->asksSkinFirst()
                         : deps.config.file &&
                               asksUiSkin(deps.options.uiSkin, deps.config.settings.uiSkin,
                                          deps.ui.skins().offered().size()));
}

bool TitleFlow::handle(const ui::UiCommand& command, CoopLink& coop, GameStarts& starts,
                       bool saveFigureLoaded) {
  if (!title_.handle(command)) {
    return false;
  }
  startChosen(coop, starts, saveFigureLoaded);
  return true;
}

void TitleFlow::startChosen(CoopLink& coop, GameStarts& starts, bool saveFigureLoaded) {
  const auto start = title_.takeStart();
  if (!start) {
    return;
  }
  const std::optional<bool> hostsCoop = coop.rooms().hostsStart(*start);
  if (!hostsCoop) {
    return;
  }
  if (start->load) {
    showLoading(*start, *hostsCoop, saveFigureLoaded);
  } else {
    starts.ask(*start);
  }
}

void TitleFlow::showLoading(const PlayStart& start, bool hostsCoop, bool saveFigureLoaded) {
  // Give the shared save indicator time to render and animate before the synchronous save read
  // starts blocking this loop.
  ui::Ui& ui = deps_.ui;
  loadAfterIndicator_ = start;
  loadAfterIndicator_->coopHost = hostsCoop;
  loadingSeconds_ = 0.0;
  ui.setSetting(SaveIndicatorTextSetting, std::string{LoadingText});
  ui.setSetting(SaveIndicatorOpacitySetting, 1.0);
  ui.setSetting(SaveIndicatorLiftSetting, 0.0);
  ui.setSetting(SaveIndicatorFigureSetting, saveFigureLoaded);
  ui.setSetting(SaveIndicatorShownSetting, true);
  ui.show(SaveIndicatorDocument);
}

void TitleFlow::tickLoad(double frameSeconds, GameStarts& starts) {
  if (!loadAfterIndicator_) {
    return;
  }
  loadingSeconds_ += std::max(0.0, frameSeconds);
  if (loadingSeconds_ >= 0.3) {
    PlayStart start = std::move(*loadAfterIndicator_);
    loadAfterIndicator_.reset();
    deps_.ui.setSetting(SaveIndicatorShownSetting, false);
    deps_.ui.hide(SaveIndicatorDocument);
    starts.start(start);
  }
}

} // namespace dwe::app
