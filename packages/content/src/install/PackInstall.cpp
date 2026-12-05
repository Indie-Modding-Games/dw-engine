#include "install/PackInstall.hpp"

#include <AssetsPak.hpp>
#include <FileSystem.hpp>

#include <format>
#include <system_error>
#include <vector>

#include "folder.hpp"

namespace dwe::content {
namespace {

// Where a pack that an install replaces goes before it is removed, in the partial folder: renamed
// away in one step, so the game never mounts half of it.
constexpr std::string_view RetiredSuffix = ".retired";

// The other form of a pack in a content folder: the archive of a folder pack, the folder of an
// archive.
std::filesystem::path otherForm(const std::filesystem::path& pack) {
  if (pack.extension() == assets::PakExtension) {
    return pack.parent_path() / pack.stem();
  }
  std::filesystem::path archive = pack;
  archive += assets::PakExtension;
  return archive;
}

// Moves a pack out of the content folder into the partial folder, in one step, then removes it.
core::Result<void> retire(const std::filesystem::path& pack, const std::filesystem::path& partial) {
  std::error_code error;
  if (!std::filesystem::exists(pack, error)) {
    return {};
  }
  std::filesystem::path retired = partial / pack.filename();
  retired += RetiredSuffix;
  std::filesystem::remove_all(retired, error);
  std::filesystem::rename(pack, retired, error);
  if (error) {
    return core::fail(std::format("{}: {}", assets::pathText(pack), error.message()));
  }
  std::filesystem::remove_all(retired, error);
  return {};
}

} // namespace

core::Result<void> installPacks(const std::filesystem::path& partial,
                                const std::filesystem::path& content) {
  std::error_code error;
  std::filesystem::create_directories(content, error);
  if (error) {
    return core::fail(error.message());
  }
  std::vector<std::filesystem::path> packs;
  // Only packs: an archive, or a folder with its manifest and a name without a dot, never what dwx
  // cook-pak (base.pak.cook) or retire() (*.retired) leave beside them.
  for (const auto& entry : std::filesystem::directory_iterator{partial, error}) {
    const std::filesystem::path& path = entry.path();
    std::error_code kind;
    const bool archive =
        path.extension() == assets::PakExtension && std::filesystem::is_regular_file(path, kind);
    const bool folder =
        !path.has_extension() && std::filesystem::is_regular_file(path / "pack.yaml", kind);
    if (archive || folder) {
      packs.push_back(path);
    }
  }
  if (error) {
    return core::fail(error.message());
  }
  for (const std::filesystem::path& pack : packs) {
    const std::filesystem::path target = content / pack.filename();
    if (isFolder(target)) {
      if (auto retired = retire(target, partial); !retired) {
        return retired;
      }
    }
    std::filesystem::rename(pack, target, error);
    if (error) {
      return core::fail(std::format("{}: {}", assets::pathText(target), error.message()));
    }
    if (auto retired = retire(otherForm(target), partial); !retired) {
      return retired;
    }
  }
  return {};
}

} // namespace dwe::content
