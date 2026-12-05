#pragma once

#include <RhiDevice.hpp>
#include <RhiImage.hpp>
#include <RhiTypes.hpp>
#include <SceneTextures.hpp>

#include <renderer/TextureStore.hpp>
#include <renderer/TextureUploads.hpp>

#include <optional>

namespace dwe::render {

// The targets of the window's scene pass, remade when the window changes size: its depth, its
// multisampled color and depth, and the texture it draws into in frames with a post drawer. A
// target dropped may still be in use by a frame in flight: dropping it defers its destruction.
class FrameTargets {
public:
  FrameTargets(rhi::Device& device, TextureStore& store, TextureUploads& uploads,
               const TargetFormats& formats)
      : device_(&device), store_(&store), uploads_(&uploads), formats_(formats) {}

  // The depth target for this frame's size; nothing if it cannot be made.
  const rhi::Image* depth(rhi::Extent extent);
  // Makes the multisampled color and depth targets for this frame's size; false if they cannot be
  // made.
  bool multisampled(rhi::Extent extent);
  [[nodiscard]] const rhi::Image& msaaColor() const { return *msaaColor_; }
  [[nodiscard]] const rhi::Image& msaaDepth() const { return *msaaDepth_; }
  // The texture the scene pass draws into in frames with a post drawer, kept in the store; nothing
  // if it cannot be made.
  const rhi::Image* sceneColor(rhi::Extent extent);
  [[nodiscard]] rhi::TextureId sceneColorId() const { return *sceneColor_; }
  // Forgets the scene color texture when Renderer::destroyTexture destroys it.
  void forget(rhi::TextureId texture);

private:
  rhi::Device* device_;
  TextureStore* store_;
  TextureUploads* uploads_;
  TargetFormats formats_;
  std::optional<rhi::Image> depth_;
  std::optional<rhi::Image> msaaColor_;
  std::optional<rhi::Image> msaaDepth_;
  std::optional<rhi::TextureId> sceneColor_;
};

} // namespace dwe::render
