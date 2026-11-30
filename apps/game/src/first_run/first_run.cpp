#include "first_run.hpp"

#include <dwe/content/disc_install.hpp>
#include <dwe/content/user_data.hpp>
#include <dwe/core/log.hpp>

#include <string>
#include <system_error>

#include "first_run_messages.hpp"
#include "first_run_screen.hpp"

namespace dwe::app {

bool needsFirstRun(const Options& options) {
  if (options.contentGiven || options.devAssets || options.autotest || options.control) {
    return false;
  }
  if (!content::hasBasePack(options.content)) {
    return true;
  }
  // Only the content the first start installed has a record: a ./content of dwx extract does not.
  const auto userData =
      platform::userDataFolder(content::UserDataOrganization, content::UserDataApplication);
  if (!userData) {
    return false;
  }
  std::error_code error;
  const bool installed = std::filesystem::equivalent(
      options.content, *userData / content::InstalledContentFolderName, error);
  if (installed && content::installIsOutdated(options.content)) {
    core::logInfo("{}", first_run::messages::OutdatedInstall);
    return true;
  }
  return false;
}

core::Result<std::optional<std::filesystem::path>>
runFirstRun(platform::Platform& platform, platform::Window& window, rhi::Device& device,
            const std::optional<std::string>& language) {
  first_run::FirstRunScreen screen{platform, window, device, language};
  return screen.run();
}

} // namespace dwe::app
