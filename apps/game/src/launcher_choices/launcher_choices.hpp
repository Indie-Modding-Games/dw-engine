#pragma once

#include <optional>

#include "../options.hpp"
#include "launcher_choices_constants.hpp"

namespace dwe::app {

// Whether this start belongs to the launcher: the platform has one and it is a player's run.
[[nodiscard]] bool launcherApplies(const Options& options, bool platformHasLauncher);

// The stored frame limit: 30 or 60 as stored, anything else is none.
[[nodiscard]] int fpsLimitChoice(const std::optional<int>& stored);
// The frame limit a run applies: low power caps it at 30.
[[nodiscard]] int effectiveFpsLimit(const std::optional<int>& stored, bool lowPower);
// How long the frame loop waits after a frame that took `frameSeconds`, to keep to `limit` frames
// a second (0 for no limit, and when the frame already took longer).
[[nodiscard]] double frameWaitSeconds(int limit, double frameSeconds);

// The stored refresh rate: 60 or 120 as stored, anything else lets the system choose.
[[nodiscard]] int refreshRateChoice(const std::optional<int>& stored);

// The stored size and opacity of the on-screen buttons, within their ranges.
[[nodiscard]] int touchScalePercent(const std::optional<int>& stored);
[[nodiscard]] int touchOpacityPercent(const std::optional<int>& stored);

} // namespace dwe::app
