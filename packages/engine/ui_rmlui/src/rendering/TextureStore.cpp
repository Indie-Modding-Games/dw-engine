#include "rendering/TextureStore.hpp"

#include <CoreLog.hpp>
#include <ImageReference.hpp>

#include <algorithm>
#include <array>
#include <utility>
#include <vector>

namespace dwe::ui {
namespace {

// Renderer textures are handed to RmlUi as their generation in the high 32 bits and their index
// plus one in the low ones, so 0 stays "no texture".
constexpr unsigned GenerationShift = 32;
constexpr std::uint64_t IndexMask = 0xFFFF'FFFFU;
static_assert(sizeof(Rml::TextureHandle) >= sizeof(std::uint64_t),
              "a texture handle must hold an index and a generation");

Rml::TextureHandle handleOf(render::TextureId texture) {
  return static_cast<Rml::TextureHandle>((std::uint64_t{texture.generation} << GenerationShift) |
                                         (std::uint64_t{texture.index} + 1));
}

render::TextureId textureOf(Rml::TextureHandle handle) {
  if (handle == 0) {
    return {};
  }
  const auto bits = static_cast<std::uint64_t>(handle);
  return {.index = static_cast<std::uint32_t>((bits & IndexMask) - 1),
          .generation = static_cast<std::uint32_t>(bits >> GenerationShift)};
}

} // namespace

TextureStore::TextureStore(TextureSources& sources, UiRenderer::Impl* gpu, HandleCounter& handles)
    : sources_{&sources}, gpu_{gpu}, handles_{&handles} {}

void TextureStore::finishSmoothings() {
  smoother_.finish([this](Rml::TextureHandle texture, const Smoothing& job) {
    const Rml::Vector2i texels{static_cast<int>(job.width), static_cast<int>(job.height)};
    if (const Rml::TextureHandle smooth = create(texels, job.pixels); smooth != 0) {
      smoothed_.insert_or_assign(texture, textureOf(smooth));
      core::logDebug("ui: smoothed an image to {}x{} in {:.0f} ms", job.width, job.height,
                     job.milliseconds);
    }
  });
}

render::TextureId TextureStore::drawn(Rml::TextureHandle texture) const {
  const auto smooth = smoothed_.find(texture);
  return smooth != smoothed_.end() ? smooth->second : textureOf(texture);
}

Rml::TextureHandle TextureStore::create(Rml::Vector2i dimensions,
                                        std::span<const std::byte> pixels) {
  if (gpu_ == nullptr) {
    return handles_->take();
  }
  const rhi::Extent extent{.width = static_cast<std::uint32_t>(dimensions.x),
                           .height = static_cast<std::uint32_t>(dimensions.y)};
  // Ui::update() runs between frames, so a queued texture can be drawn in the next one. One too big
  // for a frame's upload memory is made at once instead.
  auto texture = gpu_->renderer->queueTexture(extent, pixels);
  if (!texture) {
    texture = gpu_->renderer->createTexture(extent, pixels);
  }
  if (!texture) {
    core::logWarning("ui: {}", texture.error().message);
    return 0;
  }
  return handleOf(*texture);
}

std::optional<Rml::TextureHandle> TextureStore::borrowed(Rml::Vector2i& dimensions,
                                                         const Rml::String& source) const {
  if (gpu_ == nullptr) {
    return std::nullopt;
  }
  const auto borrowed = gpu_->borrowedTextures.find(source);
  if (borrowed == gpu_->borrowedTextures.end()) {
    return std::nullopt;
  }
  const auto extent = gpu_->renderer->textureExtent(borrowed->second);
  if (!extent) {
    return 0;
  }
  dimensions = {static_cast<int>(extent->width), static_cast<int>(extent->height)};
  return handleOf(borrowed->second);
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
    core::logWarning("ui: {}", image.error().message);
    return 0;
  }
  // RmlUi lays out and cuts sprites in the drawn size; the texture keeps every pixel.
  dimensions = {static_cast<int>(image->size.width), static_cast<int>(image->size.height)};
  std::uint32_t width = image->pixels.width;
  std::uint32_t height = image->pixels.height;
  std::vector<std::byte> pixels = std::move(image->pixels.pixels);
  const std::uint32_t doublings = TextureSources::isSmoothed(source) ? smoothDoublings(width) : 0;
  // Headless, nothing draws: the smoothed size is all a test can see.
  if (doublings > 0 && gpu_ == nullptr) {
    pixels = smoothImage(width, height, std::move(pixels), doublings, smoother_.cache());
    width <<= doublings;
    height <<= doublings;
  }
  // With a renderer the image draws filtered as it is until its smoothed pixels are ready.
  std::vector<std::byte> straight =
      doublings > 0 && gpu_ != nullptr ? pixels : std::vector<std::byte>{};
  const Rml::Vector2i texels{static_cast<int>(width), static_cast<int>(height)};
  premultiplyAlpha(pixels);
  const Rml::TextureHandle texture = create(texels, pixels);
  if (texture != 0 && TextureSources::isPixelArt(source)) {
    sharp_.insert(texture);
  }
  if (texture != 0 && !straight.empty()) {
    smoother_.start(texture, width, height, std::move(straight), doublings);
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
  smoother_.abandon(texture);
  if (gpu_ == nullptr || texture == 0) {
    return;
  }
  if (const auto smooth = smoothed_.find(texture); smooth != smoothed_.end()) {
    gpu_->renderer->destroyTexture(smooth->second);
    smoothed_.erase(smooth);
  }
  const bool lent = std::ranges::any_of(gpu_->borrowedTextures, [texture](const auto& binding) {
    return handleOf(binding.second) == texture;
  });
  if (!lent) {
    gpu_->renderer->destroyTexture(textureOf(texture));
  }
}

} // namespace dwe::ui
