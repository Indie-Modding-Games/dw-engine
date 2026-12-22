#include <cstddef>
#include <cstring>
#include <span>
#include <string_view>

#include "host/HostBindings.hpp"

namespace dwe::ui {
namespace {

RendererGfx& gfxOf(void* user) {
  return static_cast<HostState*>(user)->gfx;
}

std::span<const std::byte> bytesOf(const std::uint8_t* data, std::size_t size) {
  return std::as_bytes(std::span{data, size});
}

std::size_t rgbaBytes(std::uint32_t width, std::uint32_t height) {
  return std::size_t{width} * height * BytesPerRgbaPixel;
}

HostTexture makeTexture(void* user, std::uint32_t width, std::uint32_t height,
                        const std::uint8_t* rgba, bool mipmapped) {
  auto texture =
      gfxOf(user).createTexture(width, height, bytesOf(rgba, rgbaBytes(width, height)), mipmapped);
  if (!texture) {
    return static_cast<HostTexture>(hostFailed(*static_cast<HostState*>(user), texture.error()));
  }
  return *texture;
}

HostTexture createTexture(void* user, std::uint32_t width, std::uint32_t height,
                          const std::uint8_t* rgba) {
  return makeTexture(user, width, height, rgba, false);
}

HostTexture createMipmappedTexture(void* user, std::uint32_t width, std::uint32_t height,
                                   const std::uint8_t* rgba) {
  return makeTexture(user, width, height, rgba, true);
}

void destroyTexture(void* user, HostTexture texture) {
  gfxOf(user).destroyTexture(texture);
}

int textureNamed(void* user, const char* name, std::uint32_t length,
                 HostBorrowedTexture* borrowed) {
  const auto lent = gfxOf(user).borrowedTexture(std::string_view{name, length});
  if (!lent) {
    return 0;
  }
  *borrowed = *lent;
  return 1;
}

HostGeometry createGeometry(void* user, const UiVertex* vertices, std::uint32_t vertexCount,
                            const std::int32_t* indices, std::uint32_t indexCount) {
  auto geometry = gfxOf(user).compileGeometry(std::as_bytes(std::span{vertices, vertexCount}),
                                              std::span{indices, indexCount});
  if (!geometry) {
    return static_cast<HostGeometry>(hostFailed(*static_cast<HostState*>(user), geometry.error()));
  }
  return *geometry;
}

void releaseGeometry(void* user, HostGeometry geometry) {
  gfxOf(user).releaseGeometry(geometry);
}

int smooth(void* user, std::uint32_t width, std::uint32_t height, const std::uint8_t* rgba,
           std::uint32_t doublings, std::uint8_t* out) {
  const std::size_t bytes = rgbaBytes(width, height);
  const std::size_t grown = bytes << (2U * doublings);
  return gfxOf(user).smooth(width, height, bytesOf(rgba, bytes), doublings,
                            std::as_writable_bytes(std::span{out, grown}))
             ? 1
             : 0;
}

void cursor(void* user, const HostImage* image, std::uint32_t hotX, std::uint32_t hotY) {
  if (image == nullptr) {
    gfxOf(user).setCursor(std::nullopt);
    return;
  }
  const auto pixels = bytesOf(image->rgba, rgbaBytes(image->width, image->height));
  gfxOf(user).setCursor(UiCursor{.image = {.width = image->width,
                                           .height = image->height,
                                           .pixels = {pixels.begin(), pixels.end()}},
                                 .hotX = hotX,
                                 .hotY = hotY});
}

constexpr HostGfxTable GfxTable{.size = sizeof(HostGfxTable),
                                .texture_create = createTexture,
                                .texture_destroy = destroyTexture,
                                .texture_named = textureNamed,
                                .geometry_create = createGeometry,
                                .geometry_release = releaseGeometry,
                                .smooth = smooth,
                                .cursor = cursor,
                                .texture_create_mipmapped = createMipmappedTexture};

} // namespace

const HostGfxTable& hostGfxTable() {
  return GfxTable;
}

} // namespace dwe::ui
