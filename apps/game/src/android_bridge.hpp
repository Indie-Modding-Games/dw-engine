#pragma once

#include <dwe/core/error.hpp>

#include <filesystem>
#include <string>
#include <string_view>

// What the launcher asks of Android itself, through the game's activity (DweActivity.java, over
// JNI, the way ds_layout.cpp reads the hinge): copying between a file and an address the system's
// file dialog gave (content://), the app's own log from logcat and the system's share sheet. Off
// Android there is no activity: every call says so and does nothing.
namespace dwe::app::android {

// Copies the file at `uri` (an address the system's file dialog picked) over `file`.
core::Result<void> copyUriToFile(std::string_view uri, const std::filesystem::path& file);
// Copies `file` over the file at `uri` (an address the save dialog made).
core::Result<void> copyFileToUri(const std::filesystem::path& file, std::string_view uri);

// The app's own lines of logcat (`logcat -d` filtered to this process); empty when it cannot be
// read.
std::string collectLogcat();

// The device's model and Android version, for the head of a shared log. No account or serial.
std::string deviceSummary();

// Asks the screen for a refresh rate in hertz (60 or 120; 0 lets the system choose). A preference:
// a screen without that rate keeps its own.
core::Result<void> setPreferredRefreshRate(int hertz);

// Opens the system's share sheet with a text.
core::Result<void> shareText(std::string_view subject, std::string_view text);

// Whether the app may show notifications now (Android 13+: the player allowed them in the system's
// dialog, below that unless turned off in the settings). False off Android.
bool notificationsAllowed();

// Shows the system's dialog for the notification permission (POST_NOTIFICATIONS). The answer comes
// later: poll notificationRequestPending() and then notificationsAllowed(). False when the request
// could not be made (no activity). When Android will not ask again the dialog does not show and the
// request ends at once with the permission still missing.
bool requestNotificationPermission();
[[nodiscard]] bool notificationRequestPending();

// Starts the app again at its launcher: a second small activity in its own process
// (RestartActivity.java) waits for this process to end and opens the game's activity anew. The
// caller saves first and then ends the game as it does to close it.
core::Result<void> restartToLauncher();

// Opens this app's notification page of the system settings.
core::Result<void> openNotificationSettings();

} // namespace dwe::app::android
