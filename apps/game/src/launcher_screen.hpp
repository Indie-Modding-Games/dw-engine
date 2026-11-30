#pragma once

#include <dwe/platform/events.hpp>

#include <chrono>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>

#include "options.hpp"

namespace dwe::app {

// The launcher is the Android start screen: it opens before the game, offers Install / Play /
// Update content and a small settings page (the screen itself is runLauncher, first_run_screen.hpp,
// which draws with the first start's ImGui session). What it decides is here, as plain functions.

// What the launcher's main button does.
enum class LauncherState {
  Install, // the game's content is not there: reads the player's disc (the first start's flow)
  Play,    // the content is installed and current: starts the game
  Update,  // installed but out of date: reads the disc again (the first start's flow)
};

// Whether this build has a launcher: Android only; the desktop starts as it always did.
#ifdef __ANDROID__
inline constexpr bool LauncherPlatform = true;
#else
inline constexpr bool LauncherPlatform = false;
#endif

// Whether this start shows the launcher: the platform has one and the run is a normal game (the
// same runs that may ask for the disc, needsFirstRun: no autotest, control channel, dev assets or
// --content).
[[nodiscard]] bool launcherApplies(const Options& options, bool platformHasLauncher);

// The extension point of the later phases (downloading the content, looking for updates): whether
// newer content than the installed one is on offer. This phase has no network and no download, so
// it is always false; the update phase answers here and the launcher's main button follows.
[[nodiscard]] bool contentUpdateAvailable();

// The main button's state: not installed -> Install; installed and either read by an older
// extractor (`outdated`) or with newer content on offer -> Update; otherwise Play.
[[nodiscard]] LauncherState launcherState(bool installed, bool outdated, bool updateAvailable);

// Whether the start screen is skipped for a countdown: the player turned auto start on and the
// game can be played as it is.
[[nodiscard]] bool launcherSkipsScreen(LauncherState state, bool autoStart);

// How long the countdown shows its cancel button before the game opens.
inline constexpr std::chrono::milliseconds AutoStartDelay{2500};

// The names of the pad's accept and back buttons for the hints (a family's own face buttons; the
// buttons are by position: South accepts, East goes back, as in the game).
[[nodiscard]] std::string_view acceptButtonName(platform::GamepadFamily family);
[[nodiscard]] std::string_view backButtonName(platform::GamepadFamily family);

// The page's arrangement: a window taller than it is wide (the foldable's inner screen) stacks the
// start screen in two zones with the touch panel below; any other is the side bar's layout.
enum class LauncherLayout { Wide, Tall };
[[nodiscard]] LauncherLayout launcherLayout(float width, float height);

// The next index of `count` after a step (+1 or -1) with wrap-around: LB / RB between sections.
[[nodiscard]] int cycleSection(int current, int count, int step);

// The update channels the settings offer, and the one a stored value names (stable when empty or
// unknown). Nothing looks for updates yet: the channel is kept and shown.
inline constexpr std::string_view ChannelStable = "stable";
inline constexpr std::string_view ChannelBeta = "beta";
[[nodiscard]] std::string_view launcherChannel(const std::optional<std::string>& stored);

// The name of the pad's menu button (the one the hints show for "Settings"): the face button above.
[[nodiscard]] std::string_view menuButtonName(platform::GamepadFamily family);

// The phase of the install screen's list a step of the install belongs to (DiscInstall::step, or
// empty while the disc is being identified): 0 check the disc, 1 extract the files, 2 check the
// content, 3 cook and pack. Unknown steps count as the last phase.
inline constexpr int InstallPhaseCount = 4;
[[nodiscard]] int installPhase(std::string_view step);

// The room the install needs: the content read from the disc (about 270 MB cooked) plus the copy of
// the disc image the install stages while it reads (about 370 MB), with some margin. The sketch of
// the install screen says "about 3 GB free".
inline constexpr std::uint64_t InstallNeededBytes = 3'000'000'000ULL;

// Whether the free space is known (not 0: a folder the system cannot measure) and under what the
// install needs: the screens warn then.
[[nodiscard]] bool lowFreeSpace(std::uint64_t freeBytes);

// A size for the player in the decimal units the system's own settings use: "812 KB", "273 MB",
// "4.2 GB", "41 GB".
[[nodiscard]] std::string formatSize(std::uint64_t bytes);

// ---- Using the game on a phone: performance, on-screen buttons, text ----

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
inline constexpr int TouchScaleStep = 10;
inline constexpr int TouchOpacityMin = 30;
inline constexpr int TouchOpacityMax = 100;
inline constexpr int TouchOpacityStep = 10;
[[nodiscard]] int touchScalePercent(const std::optional<int>& stored);
[[nodiscard]] int touchOpacityPercent(const std::optional<int>& stored);

// The launcher's text size: three steps (small, normal, large) and the factor each scales text by.
inline constexpr int TextSizeSteps = 3;
inline constexpr int TextSizeNormal = 1;
[[nodiscard]] int textSizeStep(const std::optional<int>& stored);
[[nodiscard]] float textSizeFactor(int step);

// ---- Release notes ----

// Whether the release notes card shows on the start screen: the build has a version and it is not
// the one whose notes the player already dismissed (nothing seen yet shows them too: a first start
// reads what the game is). The notes are local texts packed with the game, no network.
[[nodiscard]] bool showReleaseNotes(const std::optional<std::string>& seenVersion,
                                    std::string_view currentVersion);

// ---- Notifications ----

// What the Updates section's notifications row offers: nothing when the permission is there, the
// system's dialog the first time, and the system settings once the player said no (Android shows its
// dialog only twice, then the permission can only be given there).
enum class NotificationStep { Allowed, Ask, OpenSettings };
[[nodiscard]] NotificationStep notificationStep(bool allowed, bool refusedThisRun);

// Whether turning "download when notified" on first explains the permission: it is on, and the
// notifications are not allowed.
[[nodiscard]] bool explainsNotifications(bool turningOn, bool allowed);

} // namespace dwe::app
