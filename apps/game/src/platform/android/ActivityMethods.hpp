#pragma once

#include "platform/android/ActivityMethod.hpp"

// The methods of DweActivity.java the game calls (apps/docs/architecture/android.md).
namespace dwe::app::android::activity_methods {

inline constexpr ActivityMethod Tick{.name = "tick", .signature = "()V"};
inline constexpr ActivityMethod FoldAngle{.name = "foldAngle", .signature = "()F"};
inline constexpr ActivityMethod ShakeCount{.name = "shakeCount", .signature = "()I"};
inline constexpr ActivityMethod BatteryState{.name = "batteryState", .signature = "()I"};
inline constexpr ActivityMethod SetPreferredRefreshRate{
    .name = "setPreferredRefreshRate", .signature = "(Ljava/lang/String;)Ljava/lang/String;"};
inline constexpr ActivityMethod RestartToLauncher{.name = "restartToLauncher",
                                                  .signature = "()Ljava/lang/String;"};

} // namespace dwe::app::android::activity_methods
