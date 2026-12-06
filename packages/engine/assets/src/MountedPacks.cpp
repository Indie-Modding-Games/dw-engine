#include <MountedPacks.hpp>

#include <utility>
#include <vector>

namespace dwe::assets {

core::Result<MountedPacks> mountPackFolders(const FileSystem& disk,
                                            std::span<const std::filesystem::path> folders,
                                            PackOrigin origin) {
  std::vector<FoundPack> found;
  for (const std::filesystem::path& folder : folders) {
    auto packs = findPacks(disk, folder);
    if (!packs) {
      return std::unexpected{packs.error()};
    }
    found.insert(found.end(), packs->packs.begin(), packs->packs.end());
  }
  auto opened = openPacks(disk, found, origin);
  if (!opened) {
    return std::unexpected{opened.error()};
  }
  auto files = VirtualFileSystem::mount(opened->locations);
  if (!files) {
    return std::unexpected{files.error()};
  }
  return MountedPacks{.opened = std::move(*opened), .files = std::move(*files)};
}

} // namespace dwe::assets
