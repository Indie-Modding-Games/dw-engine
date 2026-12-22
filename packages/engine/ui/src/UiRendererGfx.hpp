#pragma once

#include <UiDrawList.hpp>
#include <UiHostTables.hpp>
#include <UiHostTypes.hpp>
#include <UpscaleCache.hpp>

#include <cstdint>
#include <functional>
#include <memory>
#include <mutex>
#include <optional>
#include <span>
#include <string_view>

namespace dwe::ui {

class UiRenderer;

// The drawing behind the host's gfx table: the game's UI renderer (none: nothing is drawn), the
// upscaler's cache for the smoothed pictures and the window's cursor.
class RendererGfx {
public:
  RendererGfx(UiRenderer* renderer, std::function<void(std::optional<UiCursor>)> cursor)
      : renderer_{renderer}, cursor_{std::move(cursor)} {}

  [[nodiscard]] bool draws() const { return renderer_ != nullptr; }
  [[nodiscard]] Result<HostTexture> createTexture(std::uint32_t width, std::uint32_t height,
                                                  std::span<const std::byte> pixels,
                                                  bool mipmapped = false);
  void destroyTexture(HostTexture texture);
  [[nodiscard]] std::optional<HostBorrowedTexture> borrowedTexture(std::string_view source);
  [[nodiscard]] Result<HostGeometry> compileGeometry(std::span<const std::byte> vertices,
                                                     std::span<const std::int32_t> indices);
  void releaseGeometry(HostGeometry geometry);
  // Grows straight RGBA pixels by doublings into out; safe on any thread.
  [[nodiscard]] bool smooth(std::uint32_t width, std::uint32_t height,
                            std::span<const std::byte> pixels, std::uint32_t doublings,
                            std::span<std::byte> out) const;
  [[nodiscard]] bool takesCursor() const { return static_cast<bool>(cursor_); }
  void setCursor(std::optional<UiCursor> cursor) { cursor_(std::move(cursor)); }

  // The draws the renderer replays until the next submit: the backend's list after its update
  // (UiFrame::update), or none once the backend is gone.
  void submit(UiDrawList draws);

  // The cache the smoothed pictures are kept in between runs (Ui::setUpscaleCache).
  void setUpscaleCache(std::shared_ptr<const render::UpscaleCache> cache);

private:
  UiRenderer* renderer_;
  std::function<void(std::optional<UiCursor>)> cursor_;
  mutable std::mutex cacheTurn_;
  std::shared_ptr<const render::UpscaleCache> cache_;
};

} // namespace dwe::ui
