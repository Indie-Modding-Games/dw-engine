#include "launcher_choices.hpp"

#include <algorithm>
#include <span>

#include "../player_run.hpp"

namespace dwe::app {
namespace {

int offeredChoice(const std::optional<int>& stored, std::span<const int> offered, int none) {
  return stored && std::ranges::contains(offered, *stored) ? *stored : none;
}

} // namespace

bool launcherApplies(const Options& options, bool platformHasLauncher) {
  return platformHasLauncher && isPlayerRun(options);
}

int fpsLimitChoice(const std::optional<int>& stored) {
  return offeredChoice(stored, FpsChoices, FpsNone);
}

int effectiveFpsLimit(const std::optional<int>& stored, bool lowPower) {
  const int limit = fpsLimitChoice(stored);
  if (!lowPower) {
    return limit;
  }
  return limit == FpsNone ? FpsThirty : std::min(limit, FpsThirty);
}

int refreshRateChoice(const std::optional<int>& stored) {
  return offeredChoice(stored, RefreshChoices, RefreshAuto);
}

int touchScalePercent(const std::optional<int>& stored) {
  return std::clamp(stored.value_or(TouchPercentDefault), TouchScaleMin, TouchScaleMax);
}

int touchOpacityPercent(const std::optional<int>& stored) {
  return std::clamp(stored.value_or(TouchPercentDefault), TouchOpacityMin, TouchOpacityMax);
}

} // namespace dwe::app
