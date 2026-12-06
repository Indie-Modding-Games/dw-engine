#pragma once

#include <AssetsPak.hpp>
#include <FileSystem.hpp>
#include <TestSupportUserAssets.hpp>
#include <VirtualFileSystem.hpp>

#include <doctest/doctest.h>

#include <filesystem>
#include <memory>
#include <optional>
#include <utility>

#include "TestPackMount.hpp"

namespace dwe::test_support {

// The packs of the content folder DWE_CONTENT names (extracted from the user's disc with dwx),
// mounted. Not movable: the mounted packs point into its file systems.
class ExtractedContentPacks {
public:
  // The mounted content, or nothing when DWE_CONTENT is not set: the running case is then skipped.
  static std::unique_ptr<ExtractedContentPacks> open() {
    const std::optional<std::filesystem::path> content = userContent();
    if (!content) {
      return nullptr;
    }
    return std::unique_ptr<ExtractedContentPacks>{new ExtractedContentPacks{*content}};
  }
  ExtractedContentPacks(const ExtractedContentPacks&) = delete;
  ExtractedContentPacks& operator=(const ExtractedContentPacks&) = delete;
  ExtractedContentPacks(ExtractedContentPacks&&) = delete;
  ExtractedContentPacks& operator=(ExtractedContentPacks&&) = delete;
  ~ExtractedContentPacks() = default;

  [[nodiscard]] const assets::VirtualFileSystem& files() const { return *files_; }

private:
  explicit ExtractedContentPacks(const std::filesystem::path& content) {
    const auto found = assets::findPacks(disk_, content);
    REQUIRE_MESSAGE(found.has_value(), errorMessage(found));
    auto opened = assets::openPacks(disk_, found->packs, assets::PackOrigin::Engine);
    REQUIRE_MESSAGE(opened.has_value(), errorMessage(opened));
    opened_ = std::move(*opened);
    files_ = mountTestPacks(opened_.locations);
  }

  assets::DiskFileSystem disk_;
  assets::OpenedPacks opened_;
  std::unique_ptr<assets::VirtualFileSystem> files_;
};

// The packs of DWE_CONTENT, then the game pack of the source tree, mounted as one file system;
// nothing when DWE_CONTENT is not set. The extracted content is folders, so no opened archive has
// to outlive the mount.
inline std::optional<assets::VirtualFileSystem>
mountContentWithGamePack(const assets::DiskFileSystem& disk,
                         const std::filesystem::path& gamePack) {
  const std::optional<std::filesystem::path> content = userContent();
  if (!content) {
    return std::nullopt;
  }
  auto found = assets::findPacks(disk, *content);
  REQUIRE_MESSAGE(found.has_value(), errorMessage(found));
  found->packs.push_back({.path = gamePack, .kind = assets::FoundPack::Kind::Folder});
  const auto opened = assets::openPacks(disk, found->packs, assets::PackOrigin::Engine);
  REQUIRE_MESSAGE(opened.has_value(), errorMessage(opened));
  auto files = assets::VirtualFileSystem::mount(opened->locations);
  REQUIRE_MESSAGE(files.has_value(), errorMessage(files));
  return std::move(*files);
}

} // namespace dwe::test_support
