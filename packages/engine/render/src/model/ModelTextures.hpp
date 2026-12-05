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

// The models' textures: uploaded for the texture filter, again when it changes, and upscaled on a
// thread of their own when asked to (ModelRenderer::setUpscaleInBackground).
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
  core::Result<void> replace(GpuModel& model, std::span<const std::vector<std::byte>> pixels,
                             std::uint32_t scale);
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
