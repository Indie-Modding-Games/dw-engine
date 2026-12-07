#pragma once

#include <ModelRenderer.hpp>
#include <Renderer.hpp>
#include <SlotMap.hpp>
#include <TextureUpscaleJob.hpp>
#include <UpscaleCache.hpp>

#include <model/ModelGpu.hpp>

#include <cstddef>
#include <memory>
#include <span>
#include <vector>

namespace dwe::render {

// One of a model's images as a texture: its pixels, of this size.
struct ImageTexture {
  std::size_t image = 0;
  rhi::Extent size;
  std::vector<std::byte> pixels;
};

// The models' textures: uploaded for the texture filter, again when it changes, and upscaled (or,
// when large, filled) on a thread of their own when asked to
// (ModelRenderer::setUpscaleInBackground).
class ModelTextures {
public:
  explicit ModelTextures(Renderer& renderer) : renderer_(&renderer) {}

  [[nodiscard]] TextureFilter filter() const { return filter_; }
  // Uploads every model's textures again for another filter.
  void setFilter(TextureFilter filter, SlotMap<GpuModel>& models);
  void setCache(std::shared_ptr<const UpscaleCache> cache) { cache_ = std::move(cache); }
  void setInBackground(bool on) { inBackground_ = on; }

  core::Result<void> upload(GpuModel& model);
  // Uploads the textures whose background upscale finished.
  void poll(SlotMap<GpuModel>& models);
  // Replaces a region of one of the model's images, which the model has.
  core::Result<void> updateImage(GpuModel& model, std::size_t image, const rhi::Rect& region,
                                 std::span<const std::byte> pixels);
  // Drops a removed model's textures and its upscale.
  void release(GpuModel& model);

private:
  // Replaces the textures of the images given, all of them or none.
  core::Result<void> replace(GpuModel& model, std::span<const ImageTexture> textures);
  // Textures the GPU did not take: the images as they are, then halved until it takes them, so the
  // model never draws without its textures.
  core::Result<void> fallBack(GpuModel& model, const core::Error& error);
  core::Result<void> uploadRegion(GpuModel& model, std::size_t image, const rhi::Rect& region,
                                  std::span<const std::byte> pixels);
  void startUpscale(GpuModel& model);
  // An upscale cancelled (the model's textures went up again, or it was removed): kept until its
  // thread finishes, so dropping it never waits.
  void abandon(GpuModel& model);
  void takeUpscaled(GpuModel& model);

  Renderer* renderer_;
  TextureFilter filter_ = TextureFilter::Upscaled;
  std::shared_ptr<const UpscaleCache> cache_;
  bool inBackground_ = false;
  std::vector<std::unique_ptr<TextureUpscaleJob>> abandoned_;
};

} // namespace dwe::render
