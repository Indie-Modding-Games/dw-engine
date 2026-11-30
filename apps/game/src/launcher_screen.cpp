#include "launcher_screen.hpp"

#include <algorithm>
#include <array>
#include <format>

namespace dwe::app {

bool launcherApplies(const Options& options, bool platformHasLauncher) {
  return platformHasLauncher && !options.contentGiven && !options.devAssets && !options.autotest &&
         !options.control;
}

bool contentUpdateAvailable() {
  // Phase 2/3 hook: the update check lands here. Nothing is downloaded or asked of the network yet.
  return false;
}

LauncherState launcherState(bool installed, bool outdated, bool updateAvailable) {
  if (!installed) {
    return LauncherState::Install;
  }
  return outdated || updateAvailable ? LauncherState::Update : LauncherState::Play;
}

bool launcherSkipsScreen(LauncherState state, bool autoStart) {
  return autoStart && state == LauncherState::Play;
}

LauncherLayout launcherLayout(float width, float height) {
  return height > width ? LauncherLayout::Tall : LauncherLayout::Wide;
}

int cycleSection(int current, int count, int step) {
  if (count <= 0) {
    return 0;
  }
  return ((current + step) % count + count) % count;
}

std::string_view launcherChannel(const std::optional<std::string>& stored) {
  return stored && *stored == ChannelBeta ? ChannelBeta : ChannelStable;
}

std::string_view menuButtonName(platform::GamepadFamily family) {
  using platform::GamepadFamily;
  switch (family) {
  case GamepadFamily::PlayStation:
    return "Triangle";
  case GamepadFamily::Nintendo:
    return "X";
  case GamepadFamily::Generic:
  case GamepadFamily::Xbox:
  case GamepadFamily::Steam:
  case GamepadFamily::Touch:
    break;
  }
  return "Y";
}

int installPhase(std::string_view step) {
  if (step.empty() || step == "identify" || step == "read") {
    return 0;
  }
  if (step == "extract" || step == "write") {
    return 1;
  }
  return step == "check" ? 2 : 3;
}

std::string_view acceptButtonName(platform::GamepadFamily family) {
  using platform::GamepadFamily;
  switch (family) {
  case GamepadFamily::PlayStation:
    return "Cross";
  case GamepadFamily::Nintendo:
    return "B";
  case GamepadFamily::Generic:
  case GamepadFamily::Xbox:
  case GamepadFamily::Steam:
  case GamepadFamily::Touch:
    break;
  }
  return "A";
}

std::string_view backButtonName(platform::GamepadFamily family) {
  using platform::GamepadFamily;
  switch (family) {
  case GamepadFamily::PlayStation:
    return "Circle";
  case GamepadFamily::Nintendo:
    return "A";
  case GamepadFamily::Generic:
  case GamepadFamily::Xbox:
  case GamepadFamily::Steam:
  case GamepadFamily::Touch:
    break;
  }
  return "B";
}

bool lowFreeSpace(std::uint64_t freeBytes) {
  return freeBytes > 0 && freeBytes < InstallNeededBytes;
}

std::string formatSize(std::uint64_t bytes) {
  const double value = static_cast<double>(bytes);
  if (bytes < 1'000'000ULL) {
    return std::format("{} KB", bytes / 1000ULL);
  }
  if (bytes < 1'000'000'000ULL) {
    return std::format("{} MB", bytes / 1'000'000ULL);
  }
  return value < 1.0e10 ? std::format("{:.1f} GB", value / 1.0e9)
                        : std::format("{:.0f} GB", value / 1.0e9);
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

int textSizeStep(const std::optional<int>& stored) {
  return std::clamp(stored.value_or(TextSizeNormal), 0, TextSizeSteps - 1);
}

float textSizeFactor(int step) {
  constexpr std::array factors{0.88F, 1.0F, 1.2F};
  return factors[static_cast<std::size_t>(std::clamp(step, 0, TextSizeSteps - 1))];
}

bool showReleaseNotes(const std::optional<std::string>& seenVersion,
                      std::string_view currentVersion) {
  return !currentVersion.empty() && seenVersion.value_or(std::string{}) != currentVersion;
}

NotificationStep notificationStep(bool allowed, bool refusedThisRun) {
  return allowed ? NotificationStep::Allowed
                 : (refusedThisRun ? NotificationStep::OpenSettings : NotificationStep::Ask);
}

bool explainsNotifications(bool turningOn, bool allowed) {
  return turningOn && !allowed;
}

} // namespace dwe::app
