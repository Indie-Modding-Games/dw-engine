#include <CoreLog.hpp>
#include <RenderSceneryUpscale.hpp>
#include <RhiImage.hpp>

#include <model/ModelTextures.hpp>

#include <algorithm>
#include <cstring>
#include <utility>

namespace dwe::render {

namespace {

std::size_t texelOffset(const assets::Image& image, const rhi::Rect& region, std::uint32_t row) {
  return (((static_cast<std::size_t>(region.y) + row) * image.width) +
          static_cast<std::size_t>(region.x)) *
         4;
}

// A region of an image's pixels, row after row.
std::vector<std::byte> regionPixels(const assets::Image& image, const rhi::Rect& region) {
  std::vector<std::byte> pixels(std::size_t{region.width} * region.height * 4);
  for (std::uint32_t row = 0; row < region.height; ++row) {
    std::memcpy(pixels.data() + (static_cast<std::size_t>(row) * region.width * 4),
                image.pixels.data() + texelOffset(image, region, row),
                static_cast<std::size_t>(region.width) * 4);
  }
  return pixels;
}

void writeRegion(assets::Image& image, const rhi::Rect& region, std::span<const std::byte> pixels) {
  for (std::uint32_t row = 0; row < region.height; ++row) {
    std::memcpy(image.pixels.data() + texelOffset(image, region, row),
                pixels.data() + (static_cast<std::size_t>(row) * region.width * 4),
                static_cast<std::size_t>(region.width) * 4);
  }
}

bool sameRegion(const StaleRegion& stale, std::size_t image, const rhi::Rect& region) {
  return stale.image == image && stale.region.x == region.x && stale.region.y == region.y &&
         stale.region.width == region.width && stale.region.height == region.height;
}

} // namespace

void ModelTextures::setFilter(TextureFilter filter, SlotMap<GpuModel>& models) {
  if (filter == filter_) {
    return;
  }
  filter_ = filter;
  models.forEach([&](ModelHandle /*handle*/, GpuModel& model) {
    if (auto uploaded = upload(model); !uploaded) {
      core::logWarning("model renderer: cannot upload a model's textures again: {}",
                       uploaded.error().message);
    }
  });
}

core::Result<void> ModelTextures::upload(GpuModel& model) {
  abandon(model);
  // In the background the textures go up smooth now and doubled once the job is done.
  const bool later = inBackground_ && filter_ == TextureFilter::Upscaled;
  const TextureFilter now = later ? TextureFilter::Smooth : filter_;
  std::vector<std::vector<std::byte>> pixels;
  pixels.reserve(model.images.size());
  for (const assets::Image& image : model.images) {
    pixels.push_back(
        now == TextureFilter::Nearest
            ? image.pixels
            : modelTexturePixels(image, now == TextureFilter::Upscaled ? 1 : 0, cache_.get()));
  }
  if (auto replaced = replace(model, pixels, now == TextureFilter::Upscaled ? 2 : 1); !replaced) {
    return replaced;
  }
  if (later) {
    startUpscale(model);
  }
  return {};
}

void ModelTextures::startUpscale(GpuModel& model) {
  abandon(model);
  if (model.images.empty()) {
    return;
  }
  model.upscale = std::make_unique<TextureUpscaleJob>(
      model.images, [cache = cache_](const assets::Image& image) {
        return modelTexturePixels(image, 1, cache.get());
      });
}

core::Result<void> ModelTextures::replace(GpuModel& model,
                                          std::span<const std::vector<std::byte>> pixels,
                                          std::uint32_t scale) {
  std::vector<rhi::TextureId> made;
  for (std::size_t i = 0; i < model.images.size() && i < pixels.size(); ++i) {
    const assets::Image& image = model.images[i];
    auto texture =
        renderer_->queueTexture({.width = image.width * scale, .height = image.height * scale},
                                pixels[i], filter_ != TextureFilter::Nearest);
    if (!texture) {
      for (const rhi::TextureId other : made) {
        renderer_->destroyTexture(other);
      }
      return std::unexpected{texture.error()};
    }
    made.push_back(*texture);
  }
  for (const rhi::TextureId old : model.textures) {
    renderer_->destroyTexture(old);
  }
  model.textures = std::move(made);
  model.textureScale = scale;
  for (GpuMaterial& material : model.materials) {
    if (material.image) {
      material.texture = model.textures[*material.image];
    }
  }
  return {};
}

void ModelTextures::abandon(GpuModel& model) {
  if (!model.upscale) {
    return;
  }
  model.upscale->cancel();
  abandoned_.push_back(std::move(model.upscale));
  model.staleRegions.clear();
}

void ModelTextures::poll(SlotMap<GpuModel>& models) {
  std::erase_if(abandoned_,
                [](const std::unique_ptr<TextureUpscaleJob>& job) { return job->finished(); });
  models.forEach([&](ModelHandle /*handle*/, GpuModel& model) { takeUpscaled(model); });
}

void ModelTextures::takeUpscaled(GpuModel& model) {
  if (!model.upscale || !model.upscale->finished()) {
    return;
  }
  const std::unique_ptr<TextureUpscaleJob> job = std::move(model.upscale);
  auto pixels = job->take();
  if (!pixels || pixels->size() != model.images.size()) {
    return;
  }
  if (auto replaced = replace(model, *pixels, 2); !replaced) {
    core::logWarning("model renderer: cannot upload the upscaled textures: {}",
                     replaced.error().message);
    return;
  }
  // The regions updated while it ran, from the pixels the model has now.
  for (const StaleRegion& stale : std::exchange(model.staleRegions, {})) {
    const std::vector<std::byte> region = regionPixels(model.images[stale.image], stale.region);
    if (auto updated = uploadRegion(model, stale.image, stale.region, region); !updated) {
      core::logWarning("model renderer: cannot update an upscaled texture: {}",
                       updated.error().message);
    }
  }
  core::logDebug("model renderer: {} textures upscaled in the background in {:.0f} ms",
                 pixels->size(), job->milliseconds());
}

core::Result<void> ModelTextures::updateImage(GpuModel& model, std::size_t image,
                                              const rhi::Rect& region,
                                              std::span<const std::byte> pixels) {
  assets::Image& source = model.images[image];
  if (auto valid = rhi::checkImageWrite({.width = source.width, .height = source.height},
                                        rhi::Format::Rgba8Unorm, region, pixels.size());
      !valid) {
    return valid;
  }
  // Kept for the uploads of another filter.
  writeRegion(source, region, pixels);
  // An upscale under way doubles the pixels as they were: the region is uploaded again over its
  // result (a flame strip changes every few frames, so the upscale cannot start again each time).
  if (model.upscale && std::ranges::none_of(model.staleRegions, [&](const StaleRegion& stale) {
        return sameRegion(stale, image, region);
      })) {
    model.staleRegions.push_back({.image = image, .region = region});
  }
  return uploadRegion(model, image, region, pixels);
}

core::Result<void> ModelTextures::uploadRegion(GpuModel& model, std::size_t image,
                                               const rhi::Rect& region,
                                               std::span<const std::byte> pixels) {
  if (filter_ == TextureFilter::Nearest) {
    return renderer_->queueTextureUpdate(model.textures[image], region, pixels);
  }
  // The region alone through the filter: its edges see no neighbours, a texel at most.
  const std::uint32_t doublings = model.textureScale > 1 ? 1 : 0;
  const std::vector<std::byte> shown = upscaleRgba(region.width, region.height, pixels, doublings);
  const auto scale = static_cast<std::int32_t>(model.textureScale);
  return renderer_->queueTextureUpdate(model.textures[image],
                                       {.x = region.x * scale,
                                        .y = region.y * scale,
                                        .width = region.width * model.textureScale,
                                        .height = region.height * model.textureScale},
                                       shown);
}

void ModelTextures::release(GpuModel& model) {
  abandon(model);
  for (const rhi::TextureId texture : model.textures) {
    renderer_->destroyTexture(texture);
  }
}

} // namespace dwe::render
