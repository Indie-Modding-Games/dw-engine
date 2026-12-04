#pragma once

#include <AssetId.hpp>
#include <AssetsPak.hpp>
#include <FileSystem.hpp>
#include <VirtualFileSystem.hpp>

#include <filesystem>
#include <memory>
#include <optional>
#include <string>
#include <vector>

namespace dwe::debug {

// The packs the asset viewer browses: those of one content folder, mounted in place of the last
// ones, with a line that says what was found.
class MountedAssets {
public:
  // Mounts the packs of a folder, or none when it has none, and logs what it found.
  void mount(const std::filesystem::path& folder);

  // The mounted packs, or null when the last folder gave none.
  [[nodiscard]] const assets::VirtualFileSystem* files() const { return vfs_ ? &*vfs_ : nullptr; }
  // Every asset id of the mounted packs, sorted.
  [[nodiscard]] const std::vector<assets::AssetId>& ids() const { return ids_; }
  // What the last mount found, or why it found nothing.
  [[nodiscard]] const std::string& status() const { return status_; }

private:
  void unmount();
  void fail(std::string status);
  void describe(const std::string& folder, const std::vector<std::filesystem::path>& hidden);

  assets::DiskFileSystem disk_;
  // The .pak archives of the mounted packs; vfs_ reads through them, so it is reset first.
  std::vector<std::unique_ptr<assets::PakFileSystem>> archives_;
  std::optional<assets::VirtualFileSystem> vfs_;
  std::string status_;
  std::vector<assets::AssetId> ids_;
};

} // namespace dwe::debug
