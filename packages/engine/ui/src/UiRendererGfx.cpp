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

// Renderer textures are handed to the backend as their generation in the high 32 bits and their
// index plus one in the low ones, so 0 stays "no texture".
constexpr unsigned GenerationShift = 32;
constexpr std::uint64_t IndexMask = 0xFFFF'FFFFU;
// The version of what smoothImage returns: a change to it upscales every kept image again.
constexpr std::uint32_t SmoothImageVersion = 1;

UiTextureId idOf(render::TextureId texture) {
  return (std::uint64_t{texture.generation} << GenerationShift) |
         (std::uint64_t{texture.index} + 1);
}

render::TextureId textureOf(UiTextureId id) {
  if (id == 0) {
    return {};
  }
  return {.index = static_cast<std::uint32_t>((id & IndexMask) - 1),
          .generation = static_cast<std::uint32_t>(id >> GenerationShift)};
}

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

Result<UiTextureId> RendererGfx::createTexture(std::uint32_t width, std::uint32_t height,
                                               std::span<const std::byte> pixels) {
  if (renderer_ == nullptr) {
    return fail("ui: no renderer to make a texture with");
  }
  render::Renderer& renderer = *renderer_->impl().renderer;
  const rhi::Extent extent{.width = width, .height = height};
  // Ui::update() runs between frames, so a queued texture can be drawn in the next one. One too big
  // for a frame's upload memory is made at once instead.
  auto texture = renderer.queueTexture(extent, pixels);
  if (!texture) {
    texture = renderer.createTexture(extent, pixels);
  }
  if (!texture) {
    return std::unexpected{texture.error()};
  }
  return idOf(*texture);
}

void RendererGfx::destroyTexture(UiTextureId texture) {
  if (renderer_ == nullptr || texture == 0) {
    return;
  }
  const UiRenderer::Impl& gpu = renderer_->impl();
  const bool lent = std::ranges::any_of(gpu.borrowedTextures, [texture](const auto& binding) {
    return idOf(binding.second) == texture;
  });
  if (!lent) {
    gpu.renderer->destroyTexture(textureOf(texture));
  }
}

std::optional<BorrowedTexture> RendererGfx::borrowedTexture(std::string_view source) const {
  if (renderer_ == nullptr) {
    return std::nullopt;
  }
  const UiRenderer::Impl& gpu = renderer_->impl();
  const auto borrowed = gpu.borrowedTextures.find(source);
  if (borrowed == gpu.borrowedTextures.end()) {
    return std::nullopt;
  }
  const auto extent = gpu.renderer->textureExtent(borrowed->second);
  if (!extent) {
    return BorrowedTexture{};
  }
  return BorrowedTexture{.texture = idOf(borrowed->second),
                         .width = static_cast<int>(extent->width),
                         .height = static_cast<int>(extent->height)};
}

Result<std::shared_ptr<const UiGeometry>>
RendererGfx::compileGeometry(std::span<const std::byte> vertices, std::span<const int> indices) {
  if (renderer_ == nullptr) {
    return fail("ui: no renderer to make geometry with");
  }
  rhi::Device& device = renderer_->impl().renderer->device();
  auto vertexBuffer = rhi::Buffer::createMapped(device, rhi::BufferUsage::Vertex, vertices);
  auto indexBuffer =
      rhi::Buffer::createMapped(device, rhi::BufferUsage::Index, std::as_bytes(indices));
  if (!vertexBuffer || !indexBuffer) {
    return std::unexpected{vertexBuffer ? indexBuffer.error() : vertexBuffer.error()};
  }
  return std::make_shared<const UiGeometry>(UiGeometry{
      .vertices = std::move(*vertexBuffer),
      .indices = std::move(*indexBuffer),
      .indexCount = static_cast<std::uint32_t>(indices.size()),
  });
}

void RendererGfx::clearDraws() {
  if (renderer_ != nullptr) {
    renderer_->impl().draws.clear();
  }
}

void RendererGfx::record(const UiDrawCall& draw) {
  if (renderer_ == nullptr) {
    return;
  }
  UiRenderer::Impl& gpu = renderer_->impl();
  UiDraw recorded{
      .geometry = draw.geometry,
      .translation = {draw.translation[0], draw.translation[1]},
      .texture = draw.texture == 0 ? gpu.renderer->whiteTexture() : textureOf(draw.texture),
      .sharp = draw.sharp,
      .scissor = std::nullopt,
      .transform = glm::mat4{1.0F},
  };
  if (draw.scissor) {
    recorded.scissor = rhi::Rect{.x = draw.scissor->x,
                                 .y = draw.scissor->y,
                                 .width = draw.scissor->width,
                                 .height = draw.scissor->height};
  }
  std::memcpy(&recorded.transform, draw.transform.data(), sizeof(recorded.transform));
  gpu.draws.push_back(std::move(recorded));
}

ImageSmoothing RendererGfx::smoothing() const {
  return [cache = cache_](std::uint32_t width, std::uint32_t height, std::vector<std::byte> pixels,
                          std::uint32_t doublings) {
    return smoothImage(width, height, std::move(pixels), doublings, cache.get());
  };
}

} // namespace dwe::ui
