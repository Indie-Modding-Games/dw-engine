#pragma once

#include <AssetsPak.hpp>
#include <CoreError.hpp>
#include <FileSystem.hpp>
#include <PackManifest.hpp>
#include <VirtualFileSystem.hpp>

#include <filesystem>
#include <span>

namespace dwe::assets {

// The packs of some content folders, opened and mounted as one stack. The files read from the
// opened archives, so they are declared after them and go first.
struct MountedPacks {
  OpenedPacks opened;
  VirtualFileSystem files;
};

// Finds the packs of each folder in order (findPacks), opens them all with one origin (openPacks)
// and mounts them. The file system must outlive the result.
core::Result<MountedPacks> mountPackFolders(const FileSystem& disk,
                                            std::span<const std::filesystem::path> folders,
                                            PackOrigin origin = PackOrigin::Engine);

} // namespace dwe::assets
