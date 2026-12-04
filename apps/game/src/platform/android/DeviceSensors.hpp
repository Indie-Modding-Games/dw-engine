#pragma once

namespace dwe::app::android {

// The fold's angle in degrees (180 flat, 0 shut), or -1 without a hinge sensor (or off Android).
[[nodiscard]] float foldAngle();

// The battery's charge in percent, plus 1000 while it charges; -1 when unknown (or off Android).
[[nodiscard]] int batteryState();

// How many times the phone has been shaken since the app started; 0 off Android.
[[nodiscard]] int deviceShakeCount();

} // namespace dwe::app::android
