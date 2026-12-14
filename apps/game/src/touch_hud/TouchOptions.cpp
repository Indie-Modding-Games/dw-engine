#include "touch_hud/TouchOptions.hpp"

#include <CoreLog.hpp>

#include <cmath>

#include "launcher_choices/launcher_choices.hpp"
#include "platform/android/AndroidBridge.hpp"

namespace dwe::app {

namespace {

#ifdef __ANDROID__
constexpr bool CanAskRefreshRate = true;
#else
constexpr bool CanAskRefreshRate = false;
#endif

int whole(double value) {
  return static_cast<int>(std::lround(value));
}

} // namespace

void TouchOptions::publish() {
  const UserSettings& settings = deps_.config.settings;
  deps_.ui.setSetting(TouchScaleSetting,
                      static_cast<double>(touchScalePercent(settings.app.touchScale)));
  deps_.ui.setSetting(TouchOpacitySetting,
                      static_cast<double>(touchOpacityPercent(settings.app.touchOpacity)));
  deps_.ui.setSetting(RefreshRateSetting,
                      static_cast<double>(refreshRateChoice(settings.app.refreshRate)));
  deps_.ui.setSetting(TouchAvailableSetting, deps_.hud.available());
  deps_.ui.setSetting(RefreshRateAvailableSetting, CanAskRefreshRate);
}

void TouchOptions::applySizing() {
  deps_.hud.controls().frame().setSizing(touch::touchSizing(deps_.config.settings));
}

void TouchOptions::scale(double percent) {
  deps_.config.settings.app.touchScale = touchScalePercent(whole(percent));
  applySizing();
  deps_.config.save();
  publish();
}

void TouchOptions::opacity(double percent) {
  deps_.config.settings.app.touchOpacity = touchOpacityPercent(whole(percent));
  applySizing();
  deps_.config.save();
  publish();
}

void TouchOptions::refreshRate(double hertz) {
  const int rate = refreshRateChoice(whole(hertz));
  deps_.config.settings.app.refreshRate = rate == RefreshAuto ? std::nullopt : std::optional{rate};
  if (CanAskRefreshRate) {
    if (auto asked = android::setPreferredRefreshRate(rate); !asked) {
      core::logWarning("game: refresh rate {}: {}", rate, asked.error().message);
    }
  }
  deps_.config.save();
  publish();
}

} // namespace dwe::app
