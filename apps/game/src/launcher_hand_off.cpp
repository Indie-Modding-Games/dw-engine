#include "launcher_hand_off.hpp"

#include <dwe/assets/file_system.hpp>
#include <dwe/content/user_data.hpp>
#include <dwe/core/log.hpp>
#include <dwe/core/message.hpp>
#include <dwe/platform/platform.hpp>

#include <cstdlib>

#include "android_bridge.hpp"
#include "core/ui/Messages.hpp"
#include "custom_images/custom_images.hpp"
#include "first_run/first_run.hpp"
#include "launcher_choices/launcher_choices.hpp"

namespace dwe::app {

namespace {

void addCustomImages(Options& options) {
  const auto data =
      platform::userDataFolder(content::UserDataOrganization, content::UserDataApplication);
  if (!data) {
    return;
  }
  if (const auto images = activeCustomImagesPack(*data)) {
    options.mods.push_back(*images);
    core::logInfo("{}",
                  core::formatMessage(messages::CustomImagesMounted, assets::pathText(*images)));
  }
}

void askRefreshRate(const UserSettings& settings) {
  const int rate = refreshRateChoice(settings.app.refreshRate);
  if (rate == RefreshAuto) {
    return;
  }
  if (auto asked = android::setPreferredRefreshRate(rate); !asked) {
    core::logWarning(
        "{}", core::formatMessage(messages::RefreshRateRefused, rate, asked.error().message));
  }
}

} // namespace

std::optional<int> takeLauncherHandOff(Options& options, const UserSettings& settings) {
  if (needsFirstRun(options)) {
    core::logInfo("{}", messages::LauncherNoContent);
    if (auto restarted = android::restartToLauncher(); !restarted) {
      core::logError(
          "{}", core::formatMessage(messages::LauncherRestartFailed, restarted.error().message));
      return EXIT_FAILURE;
    }
    return EXIT_SUCCESS;
  }
  addCustomImages(options);
  askRefreshRate(settings);
  return std::nullopt;
}

void returnToLauncher() {
  if (auto restarted = android::restartToLauncher(); !restarted) {
    core::logWarning(
        "{}", core::formatMessage(messages::LauncherRestartFailed, restarted.error().message));
  }
}

} // namespace dwe::app
