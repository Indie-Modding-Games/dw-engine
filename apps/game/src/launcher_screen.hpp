#pragma once

#include <optional>

#include "options.hpp"

namespace dwe::app {

// On Android the launcher (apps/launcher, the app's home Activity) installs, updates and starts the
// game; the game goes back to it when there is no content to play. What the game decides from the
// launcher's choices is here, as plain functions.

// Whether this build has a launcher: Android only; the desktop starts as it always did.
#ifdef __ANDROID__
inline constexpr bool LauncherPlatform = true;
#else
inline constexpr bool LauncherPlatform = false;
#endif

// Whether this start belongs to the launcher: the platform has one and the run is a normal game
// (the same runs that may ask for the disc, needsFirstRun: no autotest, control channel, dev assets
// or
// --content).
[[nodiscard]] bool launcherApplies(const Options& options, bool platformHasLauncher);

// ---- Using the game on a phone: performance and on-screen buttons ----

// The frame limits the settings offer (0 is none, the display's own pace) and what a stored value
// means: 30 or 60 as stored, anything else is none.
inline constexpr int FpsNone = 0;
inline constexpr int FpsThirty = 30;
inline constexpr int FpsSixty = 60;
[[nodiscard]] int fpsLimitChoice(const std::optional<int>& stored);
// The limit a run applies: low power caps the frames at 30 (or at the stored limit when that is
// lower, which the choices never are); otherwise the stored one.
[[nodiscard]] int effectiveFpsLimit(const std::optional<int>& stored, bool lowPower);
// How long the frame loop waits after a frame that took `frameSeconds`, to keep to `limit` frames
// a second (0 for no limit, and when the frame already took longer).
[[nodiscard]] double frameWaitSeconds(int limit, double frameSeconds);

// The refresh rates to ask Android for (0: the system chooses); anything else stored is 0.
inline constexpr int RefreshAuto = 0;
inline constexpr int Refresh60 = 60;
inline constexpr int Refresh120 = 120;
[[nodiscard]] int refreshRateChoice(const std::optional<int>& stored);

// The on-screen buttons: their size in percent of the default and their opacity in percent (100 is
// how they were drawn before the setting), kept within these ranges.
inline constexpr int TouchScaleMin = 70;
inline constexpr int TouchScaleMax = 130;
inline constexpr int TouchOpacityMin = 30;
inline constexpr int TouchOpacityMax = 100;
[[nodiscard]] int touchScalePercent(const std::optional<int>& stored);
[[nodiscard]] int touchOpacityPercent(const std::optional<int>& stored);

} // namespace dwe::app
