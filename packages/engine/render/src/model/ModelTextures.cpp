#include <CoreLog.hpp>
#include <RenderSceneryUpscale.hpp>
#include <RhiImage.hpp>

#include <model/ModelTextures.hpp>

#include <algorithm>
#include <cstring>
#include <format>
#include <string>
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

bool doubled(const assets::Image& image) {
  return doubledWhenUpscaled(image.width, image.height);
}

// The mean of a channel over the 2 x 2 texels from (x, y), clamped to the image.
std::byte meanOf(const assets::Image& image, std::uint32_t x, std::uint32_t y,
                 std::size_t channel) {
  unsigned sum = 0;
  for (const std::uint32_t texel : {0U, 1U, 2U, 3U}) {
    const std::size_t sx = std::min(x + (texel % 2), image.width - 1);
    const std::size_t sy = std::min(y + (texel / 2), image.height - 1);
    sum += std::to_integer<unsigned>(image.pixels[(((sy * image.width) + sx) * 4) + channel]);
  }
  return static_cast<std::byte>((sum + 2) / 4);
}

// The image at half its size (a side of 1 stays): each texel the mean of the 2 x 2 it covers.
assets::Image halved(const assets::Image& image) {
  assets::Image half{.width = std::max(1U, image.width / 2),
                     .height = std::max(1U, image.height / 2),
                     .pixels = {}};
  half.pixels.resize(std::size_t{half.width} * half.height * 4);
  for (std::uint32_t y = 0; y < half.height; ++y) {
    for (std::uint32_t x = 0; x < half.width; ++x) {
      for (std::size_t channel = 0; channel < 4; ++channel) {
        half.pixels[(((std::size_t{y} * half.width) + x) * 4) + channel] =
            meanOf(image, x * 2, y * 2, channel);
      }
    }
  }
  return half;
}

// The image halved until it is no larger than `size`.
assets::Image shrunk(const assets::Image& image, const rhi::Extent& size) {
  assets::Image shown = image;
  while (shown.width > size.width || shown.height > size.height) {
    shown = halved(shown);
  }
  return shown;
}

// Whether, in the background, the image's texture is finished by the job: doubled, or filled when
// it is too large to fill on the frame.
bool madeLater(const assets::Image& image, TextureFilter filter) {
  return filter == TextureFilter::Upscaled || (filter == TextureFilter::Smooth && !doubled(image));
}

// The image's texture as `filter` shows it: doubled when upscaled and small enough.
ImageTexture textureOf(const assets::Image& source, std::size_t image, TextureFilter filter,
                       const UpscaleCache* cache) {
  if (filter == TextureFilter::Nearest) {
    return {.image = image,
            .size = {.width = source.width, .height = source.height},
            .pixels = source.pixels};
  }
  const std::uint32_t doublings = filter == TextureFilter::Upscaled && doubled(source) ? 1 : 0;
  return {.image = image,
          .size = {.width = source.width << doublings, .height = source.height << doublings},
          .pixels = modelTexturePixels(source, doublings, cache)};
}

// The image's texture as it is, filtered unless nearest.
ImageTexture smallTexture(const assets::Image& image, std::size_t index, TextureFilter filter) {
  return {.image = index,
          .size = {.width = image.width, .height = image.height},
          .pixels = filter == TextureFilter::Nearest ? image.pixels
                                                     : modelTexturePixels(image, 0, nullptr)};
}

std::string sizesOf(std::span<const ImageTexture> textures) {
  std::string sizes;
  for (const ImageTexture& texture : textures) {
    sizes +=
        std::format("{}{}x{}", sizes.empty() ? "" : ", ", texture.size.width, texture.size.height);
  }
  return sizes;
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
  // In the background the textures that take long to make go up plain now and finished once the
  // job is done.
  const bool later =
      inBackground_ && std::ranges::any_of(model.images, [this](const assets::Image& image) {
        return madeLater(image, filter_);
      });
  std::vector<ImageTexture> textures;
  textures.reserve(model.images.size());
  for (std::size_t image = 0; image < model.images.size(); ++image) {
    const assets::Image& source = model.images[image];
    TextureFilter now = filter_;
    if (later) {
      now = madeLater(source, filter_) && !doubled(source) ? TextureFilter::Nearest
                                                           : TextureFilter::Smooth;
    }
    textures.push_back(textureOf(source, image, now, cache_.get()));
  }
  if (auto replaced = replace(model, textures); !replaced) {
    return fallBack(model, replaced.error());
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
      model.images, [cache = cache_, filter = filter_](const assets::Image& image) {
        if (!doubled(image)) {
          return modelTexturePixels(image, 0, nullptr);
        }
        return filter == TextureFilter::Upscaled ? modelTexturePixels(image, 1, cache.get())
                                                 : std::vector<std::byte>{};
      });
}

core::Result<void> ModelTextures::replace(GpuModel& model, std::span<const ImageTexture> textures) {
  std::vector<rhi::TextureId> made;
  for (const ImageTexture& texture : textures) {
    auto queued =
        renderer_->queueTexture(texture.size, texture.pixels, filter_ != TextureFilter::Nearest);
    if (!queued) {
      for (const rhi::TextureId other : made) {
        renderer_->destroyTexture(other);
      }
      return std::unexpected{queued.error()};
    }
    made.push_back(*queued);
  }
  const std::size_t had = model.textures.size();
  model.textures.resize(model.images.size());
  model.textureSizes.resize(model.images.size());
  for (std::size_t i = 0; i < textures.size(); ++i) {
    const std::size_t image = textures[i].image;
    if (image < had) {
      renderer_->destroyTexture(model.textures[image]);
    }
    model.textures[image] = made[i];
    model.textureSizes[image] = textures[i].size;
  }
  for (GpuMaterial& material : model.materials) {
    if (material.image) {
      material.texture = model.textures[*material.image];
    }
  }
  return {};
}

core::Result<void> ModelTextures::fallBack(GpuModel& model, const core::Error& error) {
  std::vector<assets::Image> shown = model.images;
  for (;;) {
    std::vector<ImageTexture> textures;
    textures.reserve(shown.size());
    for (std::size_t image = 0; image < shown.size(); ++image) {
      textures.push_back(smallTexture(shown[image], image, filter_));
    }
    if (replace(model, textures)) {
      if (!std::exchange(model.fallbackReported, true)) {
        core::logWarning("model renderer: a model's textures could not be made ({}); it draws "
                         "them at {}",
                         error.message, sizesOf(textures));
      }
      return {};
    }
    if (std::ranges::all_of(shown, [](const assets::Image& image) {
          return image.width <= 1 && image.height <= 1;
        })) {
      return std::unexpected{error};
    }
    for (assets::Image& image : shown) {
      image = halved(image);
    }
  }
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
  std::vector<ImageTexture> textures;
  for (std::size_t image = 0; image < pixels->size(); ++image) {
    if (!(*pixels)[image].empty()) {
      const assets::Image& source = model.images[image];
      const std::uint32_t scale = doubled(source) ? 2 : 1;
      textures.push_back({.image = image,
                          .size = {.width = source.width * scale, .height = source.height * scale},
                          .pixels = std::move((*pixels)[image])});
    }
  }
  if (auto replaced = replace(model, textures); !replaced) {
    core::logWarning("model renderer: the model keeps the textures it has, the finished ones "
                     "could not be made: {}",
                     replaced.error().message);
    model.staleRegions.clear();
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
  const assets::Image& source = model.images[image];
  const rhi::Extent size = model.textureSizes[image];
  if (size.width < source.width || size.height < source.height) {
    // Made smaller (fallBack): the whole image again, at the texture's size.
    const ImageTexture texture = smallTexture(shrunk(source, size), image, filter_);
    return renderer_->queueTextureUpdate(
        model.textures[image], {.x = 0, .y = 0, .width = size.width, .height = size.height},
        texture.pixels);
  }
  if (filter_ == TextureFilter::Nearest) {
    return renderer_->queueTextureUpdate(model.textures[image], region, pixels);
  }
  // The region alone through the filter: its edges see no neighbours, a texel at most.
  const std::uint32_t scale = size.width / source.width;
  const std::vector<std::byte> shown =
      upscaleRgba(region.width, region.height, pixels, scale > 1 ? 1 : 0);
  const auto offset = static_cast<std::int32_t>(scale);
  return renderer_->queueTextureUpdate(model.textures[image],
                                       {.x = region.x * offset,
                                        .y = region.y * offset,
                                        .width = region.width * scale,
                                        .height = region.height * scale},
                                       shown);
}

void ModelTextures::release(GpuModel& model) {
  abandon(model);
  for (const rhi::TextureId texture : model.textures) {
    renderer_->destroyTexture(texture);
  }
}

} // namespace dwe::render
