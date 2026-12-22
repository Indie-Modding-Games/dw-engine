#include <RenderSceneryUpscale.hpp>
#include <UiRenderer.hpp>
#include <UiRendererGfx.hpp>
#include <UiRendererImpl.hpp>
#include <UpscaleCache.hpp>

#include <algorithm>
#include <cstring>
#include <utility>
#include <vector>

namespace dwe::ui {
namespace {

// The version of what smoothImage returns: a change to it upscales every kept image again.
constexpr std::uint32_t SmoothImageVersion = 1;

// An image a source asks to smooth, doubled by the texture upscaler the field's models get
// (render::upscaleRgba: alpha interpolated like a colour, transparent texels taking their opaque
// neighbours' colour first) until it is SmoothUpscaleWidth wide. Straight alpha in and out.
std::vector<std::byte> smoothImage(std::uint32_t width, std::uint32_t height,
                                   std::vector<std::byte> pixels, std::uint32_t doublings,
                                   const render::UpscaleCache* cache) {
  const std::size_t bytes = pixels.size() << (2U * doublings);
  render::UpscaleKey key;
  key.add(SmoothImageVersion).add(doublings).add(width).add(height);
  key.add(std::span<const std::byte>{pixels});
  if (cache != nullptr) {
    if (auto kept = cache->load(key.value(), bytes)) {
      return std::move(*kept);
    }
  }
  std::vector<std::byte> grown = render::upscaleRgba(width, height, pixels, doublings);
  if (cache != nullptr && grown.size() == bytes) {
    cache->store(key.value(), grown);
  }
  return grown;
}

} // namespace

Result<HostTexture> RendererGfx::createTexture(std::uint32_t width, std::uint32_t height,
                                               std::span<const std::byte> pixels, bool mipmapped) {
  if (renderer_ == nullptr) {
    return fail("ui: no renderer to make a texture with");
  }
  UiRenderer::Impl& gpu = renderer_->impl();
  const rhi::Extent extent{.width = width, .height = height};
  // Ui::update() runs between frames, so a queued texture can be drawn in the next one. One too big
  // for a frame's upload memory is made at once instead.
  auto texture = gpu.renderer->queueTexture(extent, pixels, mipmapped);
  if (!texture) {
    texture = gpu.renderer->createTexture(extent, pixels, mipmapped);
  }
  if (!texture) {
    return std::unexpected{texture.error()};
  }
  return gpu.textures.add(*texture);
}

void RendererGfx::destroyTexture(HostTexture texture) {
  if (renderer_ == nullptr || texture == 0) {
    return;
  }
  UiRenderer::Impl& gpu = renderer_->impl();
  const render::TextureId* made = gpu.textures.find(texture);
  if (made == nullptr || gpu.borrowed.contains(texture)) {
    return;
  }
  gpu.renderer->destroyTexture(*made);
  gpu.textures.release(texture);
}

std::optional<HostBorrowedTexture> RendererGfx::borrowedTexture(std::string_view source) {
  if (renderer_ == nullptr) {
    return std::nullopt;
  }
  UiRenderer::Impl& gpu = renderer_->impl();
  const auto lent = gpu.borrowedTextures.find(source);
  if (lent == gpu.borrowedTextures.end()) {
    return std::nullopt;
  }
  const auto extent = gpu.renderer->textureExtent(lent->second);
  if (!extent) {
    return HostBorrowedTexture{.texture = 0, .width = 0, .height = 0};
  }
  auto handle = gpu.borrowedHandles.find(source);
  if (handle == gpu.borrowedHandles.end()) {
    const std::uint32_t added = gpu.textures.add(lent->second);
    gpu.borrowed.insert(added);
    handle = gpu.borrowedHandles.emplace(lent->first, added).first;
  }
  return HostBorrowedTexture{
      .texture = handle->second, .width = extent->width, .height = extent->height};
}

Result<HostGeometry> RendererGfx::compileGeometry(std::span<const std::byte> vertices,
                                                  std::span<const std::int32_t> indices) {
  if (renderer_ == nullptr) {
    return fail("ui: no renderer to make geometry with");
  }
  UiRenderer::Impl& gpu = renderer_->impl();
  rhi::Device& device = gpu.renderer->device();
  auto vertexBuffer = rhi::Buffer::createMapped(device, rhi::BufferUsage::Vertex, vertices);
  auto indexBuffer =
      rhi::Buffer::createMapped(device, rhi::BufferUsage::Index, std::as_bytes(indices));
  if (!vertexBuffer || !indexBuffer) {
    return std::unexpected{vertexBuffer ? indexBuffer.error() : vertexBuffer.error()};
  }
  return gpu.geometries.add(std::make_shared<const UiGeometry>(UiGeometry{
      .vertices = std::move(*vertexBuffer),
      .indices = std::move(*indexBuffer),
      .indexCount = static_cast<std::uint32_t>(indices.size()),
  }));
}

void RendererGfx::releaseGeometry(HostGeometry geometry) {
  if (renderer_ != nullptr) {
    renderer_->impl().geometries.release(geometry);
  }
}

bool RendererGfx::smooth(std::uint32_t width, std::uint32_t height,
                         std::span<const std::byte> pixels, std::uint32_t doublings,
                         std::span<std::byte> out) const {
  std::shared_ptr<const render::UpscaleCache> cache;
  {
    const std::scoped_lock turn{cacheTurn_};
    cache = cache_;
  }
  const std::vector<std::byte> grown =
      smoothImage(width, height, {pixels.begin(), pixels.end()}, doublings, cache.get());
  if (grown.size() != out.size()) {
    return false;
  }
  std::ranges::copy(grown, out.begin());
  return true;
}

void RendererGfx::submit(UiDrawList draws) {
  if (renderer_ == nullptr) {
    return;
  }
  UiRenderer::Impl& gpu = renderer_->impl();
  gpu.draws = draws;
  gpu.geometries.settle();
  gpu.textures.settle();
}

void RendererGfx::setUpscaleCache(std::shared_ptr<const render::UpscaleCache> cache) {
  const std::scoped_lock turn{cacheTurn_};
  cache_ = std::move(cache);
}

} // namespace dwe::ui
