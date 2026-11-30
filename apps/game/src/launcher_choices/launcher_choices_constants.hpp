#pragma once

#include <array>

namespace dwe::app {

// Only Android has a launcher; the desktop starts as it always did.
#ifdef __ANDROID__
inline constexpr bool LauncherPlatform = true;
#else
inline constexpr bool LauncherPlatform = false;
#endif

// The frame limits the launcher offers; FpsNone keeps the display's own pace.
inline constexpr int FpsNone = 0;
inline constexpr int FpsThirty = 30;
inline constexpr int FpsSixty = 60;
inline constexpr std::array FpsChoices{FpsThirty, FpsSixty};

// The refresh rates to ask Android for; RefreshAuto lets the system choose.
inline constexpr int RefreshAuto = 0;
inline constexpr int Refresh60 = 60;
inline constexpr int Refresh120 = 120;
inline constexpr std::array RefreshChoices{Refresh60, Refresh120};

// The on-screen buttons' size and opacity, in percent of how they are drawn by default.
inline constexpr int TouchPercentDefault = 100;
inline constexpr int TouchScaleMin = 70;
inline constexpr int TouchScaleMax = 130;
inline constexpr int TouchOpacityMin = 30;
inline constexpr int TouchOpacityMax = 100;

} // namespace dwe::app
