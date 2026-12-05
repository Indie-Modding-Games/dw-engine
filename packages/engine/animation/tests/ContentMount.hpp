#pragma once

#include <AssetsPak.hpp>
#include <FileSystem.hpp>
#include <VirtualFileSystem.hpp>

#include <filesystem>
#include <memory>
#include <optional>

namespace dwe::animation::fixtures {

struct Content {
  std::filesystem::path folder;
  // The packs read through it: it outlives the VFS.
  std::unique_ptr<assets::DiskFileSystem> disk;
  std::unique_ptr<assets::VirtualFileSystem> vfs;
};

// The user's extracted content mounted (with the game pack's folder on top when asked), or nothing
// when DWE_CONTENT is not set.
std::optional<Content> mountedContent(bool withGamePack = false);

} // namespace dwe::animation::fixtures
