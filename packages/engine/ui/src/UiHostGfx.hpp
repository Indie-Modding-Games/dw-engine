#pragma once

#include <UiHostTypes.hpp>

#include <array>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <span>
#include <string_view>
#include <vector>

namespace dwe::ui {

// A texture of the host; 0 is none.
using UiTextureId = std::uint64_t;

// Geometry the host compiled for drawing; it lives while a draw or the backend holds it.
struct UiGeometry;

// A vertex of the UI's triangles: pixels, a premultiplied colour and texture coordinates.
struct UiVertex {
  std::array<float, 2> position{};
  std::array<std::uint8_t, 4> colour{};
  std::array<float, 2> texCoord{};
};

struct UiScissor {
  std::int32_t x = 0;
  std::int32_t y = 0;
  std::uint32_t width = 0;
  std::uint32_t height = 0;
};

inline constexpr std::array<float, 16> IdentityTransform{
    1.0F, 0.0F, 0.0F, 0.0F, 0.0F, 1.0F, 0.0F, 0.0F, 0.0F, 0.0F, 1.0F, 0.0F, 0.0F, 0.0F, 0.0F, 1.0F};

// One draw of the frame: a geometry moved by translation, under a column-major transform, with a
// texture (none: plain colour), its texels kept sharp or not, inside a scissor or the whole target.
struct UiDrawCall {
  std::shared_ptr<const UiGeometry> geometry;
  std::array<float, 2> translation{};
  UiTextureId texture = 0;
  bool sharp = false;
  std::optional<UiScissor> scissor;
  std::array<float, 16> transform = IdentityTransform;
};

// A texture the game lends the UI by name (runtime/<name>) and its size in texels.
struct BorrowedTexture {
  UiTextureId texture = 0;
  int width = 0;
  int height = 0;
};

// Grows an RGBA image by doublings with the field's upscaler; safe on any thread.
using ImageSmoothing =
    std::function<std::vector<std::byte>(std::uint32_t width, std::uint32_t height,
                                         std::vector<std::byte> pixels, std::uint32_t doublings)>;

// The drawing the backend asks of the host: textures, geometry, the frame's draws, image smoothing
// and the mouse cursor.
class HostGfx {
public:
  HostGfx() = default;
  HostGfx(const HostGfx&) = delete;
  HostGfx& operator=(const HostGfx&) = delete;
  HostGfx(HostGfx&&) = delete;
  HostGfx& operator=(HostGfx&&) = delete;
  virtual ~HostGfx() = default;

  // False without a renderer: nothing is drawn, textures and geometry are not made.
  [[nodiscard]] virtual bool draws() const = 0;
  // A texture of premultiplied RGBA texels.
  [[nodiscard]] virtual Result<UiTextureId> createTexture(std::uint32_t width, std::uint32_t height,
                                                          std::span<const std::byte> pixels) = 0;
  // Destroys a texture the backend made; a borrowed one stays the game's.
  virtual void destroyTexture(UiTextureId texture) = 0;
  // The texture lent under a runtime/ name; none when nothing is lent under it, and no texture
  // when the lent one is gone.
  [[nodiscard]] virtual std::optional<BorrowedTexture>
  borrowedTexture(std::string_view source) const = 0;
  // Triangles of vertices laid out as UiVertex.
  [[nodiscard]] virtual Result<std::shared_ptr<const UiGeometry>>
  compileGeometry(std::span<const std::byte> vertices, std::span<const int> indices) = 0;
  // The frame's draws: cleared before the documents render, then recorded in order.
  virtual void clearDraws() = 0;
  virtual void record(const UiDrawCall& draw) = 0;
  // Smoothing with the upscaler's cache as it is now.
  [[nodiscard]] virtual ImageSmoothing smoothing() const = 0;
  // Whether the host shows a cursor the skin picks, and the cursor (none: the system's arrow).
  [[nodiscard]] virtual bool takesCursor() const = 0;
  virtual void setCursor(std::optional<UiCursor> cursor) = 0;
};

} // namespace dwe::ui
