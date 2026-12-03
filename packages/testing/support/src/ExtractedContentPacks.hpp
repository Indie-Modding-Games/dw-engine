#pragma once

#include <dwe/assets/file_system.hpp>
#include <dwe/assets/pak.hpp>
#include <dwe/assets/virtual_file_system.hpp>
#include <dwe/test_support/user_assets.hpp>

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

} // namespace dwe::test_support
