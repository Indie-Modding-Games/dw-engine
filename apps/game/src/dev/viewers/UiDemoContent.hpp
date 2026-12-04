#pragma once

#include <AssetsPak.hpp>
#include <CoreError.hpp>
#include <FileSystem.hpp>
#include <MapDocument.hpp>
#include <VirtualFileSystem.hpp>

#include <filesystem>
#include <string>

namespace dwe::app {

// The packs of the content folder and the team's packs (content::teamPacksFolder), mounted
// together. The opened archives must outlive the file system mounted from them.
struct MountedContent {
  assets::OpenedPacks opened;
  assets::VirtualFileSystem files;
};

[[nodiscard]] core::Result<MountedContent> mountContent(const assets::FileSystem& disk,
                                                        const std::filesystem::path& content);

struct LoadedMap {
  assets::MapDocument document;
  std::string name;    // for the log
  std::string nameKey; // for the player
};

// The map, or a small walled test map when it cannot be loaded (logged).
[[nodiscard]] LoadedMap loadDemoMap(const assets::VirtualFileSystem* files, const std::string& id);

} // namespace dwe::app
