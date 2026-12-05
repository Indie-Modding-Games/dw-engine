#include "MountedAssets.hpp"

#include <CoreLog.hpp>

#include <format>
#include <system_error>
#include <utility>

namespace dwe::debug {

void MountedAssets::mount(const std::filesystem::path& folder) {
  unmount();
  const std::string text = assets::pathText(folder);
  std::error_code error;
  if (!std::filesystem::is_directory(folder, error)) {
    status_ = std::format("There is no folder '{}'.", text);
    core::logInfo("asset viewer: no content folder at '{}'", text);
  } else if (auto found = assets::findPacks(disk_, folder); !found) {
    fail(found.error().message);
  } else if (found->packs.empty()) {
    status_ = std::format("There are no packs in '{}'.", text);
    core::logInfo("asset viewer: no packs in '{}'", text);
  } else if (auto opened = assets::openPacks(disk_, found->packs, assets::PackOrigin::Engine);
             !opened) {
    fail(opened.error().message);
  } else if (auto vfs = assets::VirtualFileSystem::mount(opened->locations); !vfs) {
    fail(vfs.error().message);
  } else {
    archives_ = std::move(opened->archives);
    vfs_.emplace(std::move(*vfs));
    ids_ = vfs_->ids();
    describe(text, found->hidden);
  }
}

void MountedAssets::unmount() {
  vfs_.reset();
  archives_.clear();
  ids_.clear();
}

void MountedAssets::fail(std::string status) {
  status_ = std::move(status);
  core::logWarning("asset viewer: {}", status_);
}

void MountedAssets::describe(const std::string& folder,
                             const std::vector<std::filesystem::path>& hidden) {
  std::string stack;
  for (const assets::MountedPack& pack : vfs_->packs()) {
    stack += std::format("{}{} {} ({})", stack.empty() ? "" : ", ", pack.manifest.id,
                         assets::formatVersion(pack.manifest.version),
                         assets::layerName(pack.manifest.layer));
  }
  status_ =
      std::format("{} assets. Packs from the bottom of the stack up: {}.", ids_.size(), stack);
  core::logInfo("asset viewer: mounted '{}': {} assets; packs {}", folder, ids_.size(), stack);
  for (const std::filesystem::path& left : hidden) {
    status_ +=
        std::format(" {} is left out: the folder with its name is used.", assets::pathText(left));
    core::logInfo("asset viewer: '{}' left out: the folder with its name is used",
                  assets::pathText(left));
  }
}

} // namespace dwe::debug
