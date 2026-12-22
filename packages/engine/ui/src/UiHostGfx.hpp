#pragma once

#include <UiHostTables.hpp>
#include <UiHostTypes.hpp>

#include <cstddef>
#include <cstdint>
#include <functional>
#include <optional>
#include <span>
#include <string_view>
#include <vector>

namespace dwe::ui {

// A texture of the host; 0 is none.
using UiTextureId = HostTexture;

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

// The drawing the backend asks of the host over its gfx table: textures, geometry, image smoothing
// and the mouse cursor. The frame's draws go back in the backend's draw list (UiDrawList.hpp).
class HostGfx {
public:
  explicit HostGfx(const HostTables& host) : host_{&host} {}

  // False without a renderer: nothing is drawn, textures and geometry are not made.
  [[nodiscard]] bool draws() const { return (host_->caps & HostCapGpuDraw) != 0; }
  // A texture of premultiplied RGBA texels, with mip maps when asked and the host can (ABI 1.4).
  [[nodiscard]] Result<UiTextureId> createTexture(std::uint32_t width, std::uint32_t height,
                                                  std::span<const std::byte> pixels,
                                                  bool mipmapped = false) const;
  // Destroys a texture the backend made; a borrowed one stays the game's.
  void destroyTexture(UiTextureId texture) const;
  // The texture lent under a runtime/ name; none when nothing is lent under it, and no texture
  // when the lent one is gone.
  [[nodiscard]] std::optional<BorrowedTexture> borrowedTexture(std::string_view source) const;
  // Triangles of vertices laid out as UiVertex.
  [[nodiscard]] Result<HostGeometry> compileGeometry(std::span<const std::byte> vertices,
                                                     std::span<const int> indices) const;
  void releaseGeometry(HostGeometry geometry) const;
  // Smoothing with the host's upscaler.
  [[nodiscard]] ImageSmoothing smoothing() const;
  // Whether the host shows a cursor the skin picks, and the cursor (none: the system's arrow).
  [[nodiscard]] bool takesCursor() const { return (host_->caps & HostCapCursor) != 0; }
  void setCursor(const std::optional<UiCursor>& cursor) const;

private:
  const HostTables* host_;
};

} // namespace dwe::ui
