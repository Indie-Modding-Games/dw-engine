#pragma once

#include <CoreError.hpp>

// What the game asks of Android itself, through its activity (DweActivity.java, over JNI, the way
// platform/android/DeviceSensors.cpp reads the hinge). Off Android there is no activity: every call
// says so and does nothing.
namespace dwe::app::android {

// Asks the screen for a refresh rate in hertz (60 or 120; 0 lets the system choose). A preference:
// a screen without that rate keeps its own.
core::Result<void> setPreferredRefreshRate(int hertz);

// Starts the app again at its launcher: a second small activity in its own process
// (RestartActivity.java) waits for this process to end and opens the launcher anew. The caller
// saves first and then ends the game as it does to close it.
core::Result<void> restartToLauncher();

} // namespace dwe::app::android
