#pragma once

#include <AssetId.hpp>
#include <RhiDevice.hpp>
#include <RhiTexture.hpp>
#include <VirtualFileSystem.hpp>

#include <vulkan/vulkan.h>

#include <cstddef>
#include <optional>
#include <string>
#include <string_view>

namespace dwe::debug {

// The asset viewer's preview of the selected asset: its PNG or KTX2 texture on the GPU, drawn at a
// whole zoom, or why it has none.
class AssetPreview {
public:
  explicit AssetPreview(rhi::Device& device) : device_(&device) {}

  AssetPreview(const AssetPreview&) = delete;
  AssetPreview& operator=(const AssetPreview&) = delete;
  AssetPreview(AssetPreview&&) = delete;
  AssetPreview& operator=(AssetPreview&&) = delete;
  ~AssetPreview();

  // Loads an asset's texture in place of the last one; an asset that is not a texture has none.
  void show(const assets::VirtualFileSystem& vfs, const assets::AssetId& id);

  // Lets the texture go.
  void clear();

  // Builds the preview's widgets: the texture and its zoom, or why there is none.
  void draw();

private:
  struct Shown {
    rhi::Texture texture;
    VkDescriptorSet descriptor;
    std::size_t fileBytes;
    std::string_view stored; // how the file stores the texture
  };

  rhi::Device* device_;
  std::optional<Shown> shown_;
  std::string error_;
  int zoom_ = 1;
};

} // namespace dwe::debug
