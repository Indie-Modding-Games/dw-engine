#pragma once

#include <CommandList.hpp>
#include <CoreError.hpp>
#include <RenderDrawer.hpp>
#include <RhiDevice.hpp>
#include <RhiImage.hpp>
#include <RhiTypes.hpp>
#include <UploadRing.hpp>

#include <cstdint>
#include <optional>
#include <span>
#include <vector>

namespace dwe::render {

class TextureStore;

// A depth-tested scene rendered into a texture before the window passes.
struct TextureScene {
  rhi::TextureId target;
  std::span<Drawer* const> drawers;
  // Draw over what the target holds instead of clearing it first (its depth is cleared anyway): for
  // drawers that redraw only what changed.
  bool keep = false;
};

// The formats of the renderer's targets.
struct TargetFormats {
  rhi::Format color = rhi::Format::Undefined;
  rhi::Format depth = rhi::Format::Undefined;
  // Samples per pixel of the multisampled scene: 4, or what the GPU takes below that; 1 when it
  // takes none.
  std::uint32_t samples = 1;
};

// The textures scenes are drawn into (TextureScene), each with its own depth buffer, drawn before
// the window's passes. Release them with Renderer::destroyTexture.
class SceneTextures {
public:
  SceneTextures(rhi::Device& device, TextureStore& store, const TargetFormats& formats)
      : device_(&device), store_(&store), formats_(formats) {}

  // A transparent sampled target compatible with scene pipelines. Do not upload pixels into it.
  core::Result<rhi::TextureId> create(rhi::Extent extent);
  // The same for a scene showing a whole screen of `shape` (the original's 320 x 240, the menus'
  // 3D figures): each frame draws it at the window's size (screen_target.hpp: screenTargetExtent),
  // remade under the same id when the window's size changes. Drawers see that size in their
  // contexts.
  core::Result<rhi::TextureId> createScreen(rhi::Extent shape);

  // Gives a target another size under the same id; nothing when it has that size already.
  void resize(rhi::TextureId texture, rhi::Extent extent);
  // Remakes the screen targets whose size is not the window's.
  void fit(rhi::Extent window);
  void prepare(rhi::UploadRing& upload, const TextureScene& scene) const;
  void draw(rhi::CommandList& commands, rhi::UploadRing& upload, const TextureScene& scene,
            bool multisampling);
  void forget(rhi::TextureId texture);

private:
  struct Target {
    rhi::TextureId color;
    rhi::Image depth;
    // A screen target's shape: it follows the window's size.
    std::optional<rhi::Extent> shape;
    // Multisampled, it draws into these, averaged into its color at the end of its pass.
    std::optional<rhi::Image> msaaColor;
    std::optional<rhi::Image> msaaDepth;
  };

  core::Result<rhi::TextureId> add(rhi::Extent extent, std::optional<rhi::Extent> shape);
  // Remakes the target's images at `wanted`, waiting for the GPU unless `idle` says it did already;
  // false, the target then keeping its size for good, when they cannot be made.
  bool remake(Target& target, rhi::Extent wanted, bool& idle);
  // Whether the target draws multisampled this frame, making its multisampled images when needed.
  bool multisampled(Target& target, rhi::Extent extent, bool multisampling);
  [[nodiscard]] const rhi::Image* colorOf(rhi::TextureId texture) const;

  rhi::Device* device_;
  TextureStore* store_;
  TargetFormats formats_;
  std::vector<Target> targets_;
};

} // namespace dwe::render
