#pragma once

#include <AssetId.hpp>
#include <RhiDevice.hpp>

#include <array>
#include <filesystem>
#include <optional>

#include "AssetIdList.hpp"
#include "AssetPreview.hpp"
#include "MountedAssets.hpp"

namespace dwe::debug {

// The overlay's asset browser: mounts the packs of a content folder, lists their asset ids by their
// first segment and shows the PNG textures, with the pack that provides each asset and the packs it
// overrides.
class AssetViewer {
public:
  explicit AssetViewer(rhi::Device& device) : preview_(device) {}

  // Mounts the packs of a folder in place of the ones mounted before, and logs what it found.
  void mount(const std::filesystem::path& folder);

  // Builds the window; open turns false when it is closed.
  void draw(bool& open);

private:
  void drawFolder();
  void drawDetails(const assets::VirtualFileSystem& vfs);

  std::array<char, 512> folder_{};
  MountedAssets content_;
  AssetIdList list_;
  std::optional<assets::AssetId> selected_;
  AssetPreview preview_;
};

} // namespace dwe::debug
