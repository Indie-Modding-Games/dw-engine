#pragma once

#include <CoreError.hpp>
#include <FrameCapture.hpp>
#include <RenderDrawer.hpp>
#include <RhiBindless.hpp>
#include <RhiDevice.hpp>
#include <RhiPipeline.hpp>
#include <RhiTypes.hpp>
#include <SceneTextures.hpp>

#include <array>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <span>

namespace dwe::rhi {
struct TextureDesc;
}

namespace dwe::render {

// A texture of the renderer: its index in the bindless table, which shaders take to sample it.
using TextureId = rhi::TextureId;

class ModelPipelines;
struct RendererParts;

struct RendererDesc {
  // How many textures may exist at once (clamped to what the GPU supports).
  std::uint32_t maxTextures = 4096;
  // Bytes of per-frame data (joint matrices, UI vertices) each frame may upload.
  std::size_t uploadBytesPerFrame = std::size_t{16} << 20U;
};

// One frame: what each pass draws, in order. Drawers are borrowed for the call. Name every field
// (an empty span for a pass with nothing to draw): the build warns about missing ones.
struct FrameDesc {
  std::array<float, 4> clearColor{0.0F, 0.0F, 0.0F, 1.0F};
  // The 3D scene, with depth.
  std::span<Drawer* const> scene;
  // 2D on top of the scene, without depth: the game's UI.
  std::span<Drawer* const> ui;
  // Recorded last, still inside the UI pass, with the raw frame: the debug overlay (Dear ImGui).
  // Nothing is recorded after it in the frame, so it may change any state (pipelines, descriptor
  // sets) it likes.
  std::function<void(const rhi::Frame&)> overlay = nullptr;
  std::span<const TextureScene> textureScenes = {};
  // A pass over the finished scene, under the UI (Pass::Post): when set, the scene pass draws into
  // a texture the window's size instead of the window, and this drawer draws that texture
  // (DrawContext::sceneColor) into the window before the UI. The field's light and colour pass.
  Drawer* post = nullptr;
  // The top-left part of the window the scene, post and ui draw in; empty for the whole window.
  std::optional<rhi::Extent> region = std::nullopt;
  // 2D over the whole window whatever the region, drawn after ui (touch buttons, the DS panel).
  std::span<Drawer* const> screen = {};
  // The scene's resolution as a fraction of the region; below 1 it is stretched back.
  float sceneScale = 1.0F;
};

// The render foundation (apps/docs/architecture/render.md): owns the bindless table, the upload
// ring, the depth target that follows the window and the textures, and runs each frame's passes
// (scene with depth → post, when the frame has one → UI → debug overlay). The map, model and UI
// code plug in as Drawers and make their pipelines with createPipeline.
class Renderer {
public:
  // The device must outlive the renderer.
  static core::Result<std::unique_ptr<Renderer>> create(rhi::Device& device,
                                                        const RendererDesc& desc = {});
  // The images go to Device::destroyLater, like the table and its set: nothing here waits for the
  // GPU.
  ~Renderer();

  // Draws and presents one frame. Returns false when there was nothing to draw into (the window is
  // minimized or its swapchain was just rebuilt); the caller may then wait for events.
  bool renderFrame(const FrameDesc& frame);

  // A pipeline for one pass: desc's color and depth formats are filled in with that pass's targets,
  // and a scene pipeline also gets its variant for the multisampled scene (setMultisampling).
  core::Result<rhi::GraphicsPipeline> createPipeline(rhi::GraphicsPipelineDesc desc, Pass pass);

  // Antialiasing of the 3D scene (an engine improvement; apps/docs/architecture/render.md): the
  // scene pass draws into multisampled targets (4 samples per pixel, or what the GPU takes below
  // that), averaged into the frame at its end, so the edges of models are smooth instead of
  // stairs. Pixels inside a triangle, the map's background and the depth layers look the same
  // (their fragments still run once per pixel). Off draws one sample per pixel, the original's
  // look. Applies from the next frame.
  void setMultisampling(bool on);

  // Creates a texture from 8-bit RGBA pixels (extent.width * extent.height * 4 bytes, rows from the
  // top), or a transparent one when pixels is empty. Sampled with the bindless table's samplers. It
  // waits for the GPU: for load time. While the game runs, use queueTexture. A mipmapped texture
  // has its mip chain (rhi::ImageDesc::mipmapped), remade from the pixels on every write.
  core::Result<TextureId> createTexture(rhi::Extent extent, std::span<const std::byte> pixels = {},
                                        bool mipmapped = false);

  // Replaces a region of a texture (region.width * region.height * 4 bytes). Frames already
  // submitted keep the old pixels. It waits for the GPU: for load time. While the game runs, use
  // queueTextureUpdate.
  core::Result<void> updateTexture(TextureId texture, const rhi::Rect& region,
                                   std::span<const std::byte> pixels);

  // Like createTexture, without waiting: the id is usable at once and the pixels (a copy is kept)
  // are uploaded in the next frame, before its passes. Called between frames or in Drawer::prepare,
  // the texture can be drawn in that next frame; called in Drawer::draw, only from the frame after.
  // Pixels larger than a frame's upload memory less the passes' share (textureBandRows) go up in
  // bands of rows over the next frames: textureWritePending says when the last one is in.
  core::Result<TextureId> queueTexture(rhi::Extent extent, std::span<const std::byte> pixels = {},
                                       bool mipmapped = false);

  // Like updateTexture, without waiting: the region is copied in the next frame, before its passes,
  // with the timing of queueTexture. Queued updates apply in the order they were queued; one that
  // does not fit in that frame's upload memory waits for the next frame, with the ones after it.
  core::Result<void> queueTextureUpdate(TextureId texture, const rhi::Rect& region,
                                        std::span<const std::byte> pixels);

  // Destroys a texture (scene textures too) and drops its queued updates. Its id must not be drawn
  // with afterwards; the index is reused once the frames in flight finish. Ids that name no texture
  // (destroyed already) are ignored with a warning.
  void destroyTexture(TextureId texture);

  // Whether a queued upload into the texture still waits: after the frame's copies (in
  // Drawer::draw), one that did not fit in this frame.
  [[nodiscard]] bool textureWritePending(TextureId texture) const;

  // The size of a texture, or nothing when the id names none.
  [[nodiscard]] std::optional<rhi::Extent> textureExtent(TextureId texture) const;

  // A 1x1 opaque white texture, for untextured draws.
  [[nodiscard]] TextureId whiteTexture() const;

  // The textures scenes are drawn into (FrameDesc::textureScenes).
  [[nodiscard]] SceneTextures& sceneTextures();

  [[nodiscard]] rhi::Device& device() const;
  [[nodiscard]] const rhi::BindlessTable& bindless() const;
  // The size of the targets of the last frame drawn (the window's size in pixels).
  [[nodiscard]] rhi::Extent targetExtent() const;

  // Reads the next frame drawn back to the CPU, as it is presented, and calls `done` with it once
  // the GPU has finished it (renderFrame waits). For the screenshots of scripted runs, not for
  // every frame. A new request replaces one still waiting, which is then never called.
  void captureNextFrame(std::function<void(core::Result<rhi::CapturedImage>)> done);

private:
  friend class ModelPipelines;
  friend core::Result<TextureId> createPackedTexture(Renderer& renderer,
                                                     const rhi::TextureDesc& desc);

  explicit Renderer(std::unique_ptr<RendererParts> parts);

  std::unique_ptr<RendererParts> parts_;
};

} // namespace dwe::render
