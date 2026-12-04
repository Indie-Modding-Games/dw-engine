#include "content_mount.hpp"

#include <dwe/assets/dev_asset_sources.hpp>
#include <dwe/content/dev_assets.hpp>
#include <dwe/content/user_data.hpp>
#include <dwe/core/log.hpp>
#include <dwe/platform/platform.hpp>

#include <filesystem>
#include <utility>

#include "core/content/ModProbe.hpp"
#include "core/content/MountReport.hpp"

namespace dwe::app {
namespace {

core::Result<std::unique_ptr<content::GameContent>> mount(const Options& options, bool withUiAddons,
                                                          const content::ModCheck& modCheck) {
  assets::DevAssetSources devAssets;
  if (options.devAssets) {
    auto opened = content::openDevAssets();
    if (!opened) {
      return std::unexpected{opened.error()};
    }
    devAssets = std::move(*opened);
  }
  std::filesystem::path userData;
  if (withUiAddons) {
    if (auto folder =
            platform::userDataFolder(content::UserDataOrganization, content::UserDataApplication)) {
      userData = std::move(*folder);
    } else {
      core::logWarning("game: no UI addons from the user data folder: {}", folder.error().message);
    }
  }
  return content::GameContent::mount(options.content, options.mods, devAssets, userData,
                                     options.species, modCheck);
}

} // namespace

core::Result<std::unique_ptr<content::GameContent>> mountGameContent(const Options& options,
                                                                     bool withUiAddons) {
  return mount(options, withUiAddons, {});
}

core::Result<std::unique_ptr<content::GameContent>>
mountGameContent(const Options& options, bool withUiAddons, modules::LoadReport& report) {
  const std::string ruleset = options.ruleset;
  auto mounted = mount(options, withUiAddons, [ruleset](const assets::VirtualFileSystem& files) {
    return probeNewGames(files, ruleset);
  });
  if (!mounted) {
    return mounted;
  }
  reportMount(**mounted, report, !options.loadReport.empty());
  if (auto kept = report.keepWritten(options.loadReport); !kept) {
    core::logWarning("game: {}", kept.error().message);
  }
  return mounted;
}

} // namespace dwe::app
