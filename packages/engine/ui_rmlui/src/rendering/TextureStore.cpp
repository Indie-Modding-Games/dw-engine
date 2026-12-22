#include "rendering/TextureStore.hpp"

#include <UiImageReference.hpp>

#include <algorithm>
#include <array>
#include <utility>
#include <vector>

namespace dwe::ui {

static_assert(sizeof(Rml::TextureHandle) >= sizeof(UiTextureId),
              "a texture handle must hold a texture of the host");

TextureStore::TextureStore(TextureSources& sources, const HostGfx& gfx, HandleCounter& handles,
                           const HostLog& log)
    : sources_{&sources}, gfx_{&gfx}, handles_{&handles}, log_{&log} {}

void TextureStore::finishSmoothings() {
  smoother_.finish([this](Rml::TextureHandle texture, const Smoothing& job) {
    const Rml::Vector2i texels{static_cast<int>(job.width), static_cast<int>(job.height)};
    if (const Rml::TextureHandle smooth = create(texels, job.pixels, mipmapped_.contains(texture));
        smooth != 0) {
      smoothed_.insert_or_assign(texture, static_cast<UiTextureId>(smooth));
      log_->debug("ui: smoothed an image to {}x{} in {:.0f} ms", job.width, job.height,
                  job.milliseconds);
    }
  });
}

UiTextureId TextureStore::drawn(Rml::TextureHandle texture) const {
  const auto smooth = smoothed_.find(texture);
  return smooth != smoothed_.end() ? smooth->second : static_cast<UiTextureId>(texture);
}

Rml::TextureHandle TextureStore::create(Rml::Vector2i dimensions, std::span<const std::byte> pixels,
                                        bool mipmapped) {
  if (!gfx_->draws()) {
    return handles_->take();
  }
  auto texture = gfx_->createTexture(static_cast<std::uint32_t>(dimensions.x),
                                     static_cast<std::uint32_t>(dimensions.y), pixels, mipmapped);
  if (!texture) {
    log_->warning("ui: {}", texture.error().message);
    return 0;
  }
  return static_cast<Rml::TextureHandle>(*texture);
}

std::optional<Rml::TextureHandle> TextureStore::borrowed(Rml::Vector2i& dimensions,
                                                         const Rml::String& source) const {
  if (!gfx_->draws()) {
    return std::nullopt;
  }
  const std::optional<BorrowedTexture> lent = gfx_->borrowedTexture(source);
  if (!lent) {
    return std::nullopt;
  }
  if (lent->texture == 0) {
    return 0;
  }
  dimensions = {lent->width, lent->height};
  return static_cast<Rml::TextureHandle>(lent->texture);
}

Rml::TextureHandle TextureStore::load(Rml::Vector2i& dimensions, const Rml::String& source) {
  if (const auto lent = borrowed(dimensions, source)) {
    return *lent;
  }
  // Optional runtime images have no file fallback (for example when a species has no model, or a
  // test without a renderer): one the game has not bound draws as a transparent pixel, which RmlUi
  // takes as loaded instead of warning that it could not load it.
  if (source.starts_with("runtime/")) {
    dimensions = {1, 1};
    constexpr std::array<std::byte, 4> Transparent{};
    return create(dimensions, Transparent);
  }
  return loadImage(dimensions, source);
}

Rml::TextureHandle TextureStore::loadImage(Rml::Vector2i& dimensions, const Rml::String& source) {
  auto image = sources_->load(source);
  if (!image) {
    log_->warning("ui: {}", image.error().message);
    return 0;
  }
  // RmlUi lays out and cuts sprites in the drawn size; the texture keeps every pixel.
  dimensions = {static_cast<int>(image->size.width), static_cast<int>(image->size.height)};
  std::uint32_t width = image->pixels.width;
  std::uint32_t height = image->pixels.height;
  std::vector<std::byte> pixels = std::move(image->pixels.pixels);
  const std::uint32_t doublings = TextureSources::isSmoothed(source) ? smoothDoublings(width) : 0;
  // Headless, nothing draws: the smoothed size is all a test can see.
  if (doublings > 0 && !gfx_->draws()) {
    pixels = gfx_->smoothing()(width, height, std::move(pixels), doublings);
    width <<= doublings;
    height <<= doublings;
  }
  // With a renderer the image draws filtered as it is until its smoothed pixels are ready.
  std::vector<std::byte> straight =
      doublings > 0 && gfx_->draws() ? pixels : std::vector<std::byte>{};
  const Rml::Vector2i texels{static_cast<int>(width), static_cast<int>(height)};
  premultiplyAlpha(pixels);
  const bool mipmapped = TextureSources::isMipmapped(source);
  const Rml::TextureHandle texture = create(texels, pixels, mipmapped);
  if (texture != 0 && mipmapped) {
    mipmapped_.insert(texture);
  }
  if (texture != 0 && TextureSources::isPixelArt(source)) {
    sharp_.insert(texture);
  }
  if (texture != 0 && !straight.empty()) {
    smoother_.start(texture, width, height, std::move(straight), doublings, gfx_->smoothing());
  }
  return texture;
}

Rml::TextureHandle TextureStore::generate(Rml::Span<const Rml::byte> source,
                                          Rml::Vector2i dimensions) {
  const bool sharp = std::exchange(nextGeneratedSharp_, false);
  const Rml::TextureHandle texture =
      create(dimensions, std::as_bytes(std::span{source.data(), source.size()}));
  if (texture != 0 && sharp) {
    sharp_.insert(texture);
  }
  return texture;
}

void TextureStore::release(Rml::TextureHandle texture) {
  sharp_.erase(texture);
  mipmapped_.erase(texture);
  smoother_.abandon(texture);
  if (!gfx_->draws() || texture == 0) {
    return;
  }
  if (const auto smooth = smoothed_.find(texture); smooth != smoothed_.end()) {
    gfx_->destroyTexture(smooth->second);
    smoothed_.erase(smooth);
  }
  gfx_->destroyTexture(static_cast<UiTextureId>(texture));
}

} // namespace dwe::ui
