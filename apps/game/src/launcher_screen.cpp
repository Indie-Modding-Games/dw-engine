#include "launcher_screen.hpp"

#include <algorithm>

namespace dwe::app {

bool launcherApplies(const Options& options, bool platformHasLauncher) {
  return platformHasLauncher && !options.contentGiven && !options.devAssets && !options.autotest &&
         !options.control;
}

int fpsLimitChoice(const std::optional<int>& stored) {
  return stored && (*stored == FpsThirty || *stored == FpsSixty) ? *stored : FpsNone;
}

int effectiveFpsLimit(const std::optional<int>& stored, bool lowPower) {
  const int limit = fpsLimitChoice(stored);
  if (!lowPower) {
    return limit;
  }
  return limit == FpsNone ? FpsThirty : std::min(limit, FpsThirty);
}

double frameWaitSeconds(int limit, double frameSeconds) {
  if (limit <= 0) {
    return 0.0;
  }
  return std::max(0.0, 1.0 / static_cast<double>(limit) - frameSeconds);
}

int refreshRateChoice(const std::optional<int>& stored) {
  return stored && (*stored == Refresh60 || *stored == Refresh120) ? *stored : RefreshAuto;
}

int touchScalePercent(const std::optional<int>& stored) {
  return std::clamp(stored.value_or(100), TouchScaleMin, TouchScaleMax);
}

int touchOpacityPercent(const std::optional<int>& stored) {
  return std::clamp(stored.value_or(TouchOpacityMax), TouchOpacityMin, TouchOpacityMax);
}

} // namespace dwe::app
