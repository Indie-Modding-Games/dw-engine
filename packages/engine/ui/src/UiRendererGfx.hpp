#pragma once

#include <UiHostGfx.hpp>

#include <functional>
#include <memory>
#include <optional>
#include <span>
#include <string_view>

namespace dwe::render {
class UpscaleCache;
} // namespace dwe::render

namespace dwe::ui {

class UiRenderer;

// The game's UI renderer behind HostGfx (none: nothing is drawn), the upscaler's cache for the
// smoothed pictures and the window's cursor.
class RendererGfx final : public HostGfx {
public:
  RendererGfx(UiRenderer* renderer, std::function<void(std::optional<UiCursor>)> cursor)
      : renderer_{renderer}, cursor_{std::move(cursor)} {}

  [[nodiscard]] bool draws() const override { return renderer_ != nullptr; }
  [[nodiscard]] Result<UiTextureId> createTexture(std::uint32_t width, std::uint32_t height,
                                                  std::span<const std::byte> pixels) override;
  void destroyTexture(UiTextureId texture) override;
  [[nodiscard]] std::optional<BorrowedTexture>
  borrowedTexture(std::string_view source) const override;
  [[nodiscard]] Result<std::shared_ptr<const UiGeometry>>
  compileGeometry(std::span<const std::byte> vertices, std::span<const int> indices) override;
  void clearDraws() override;
  void record(const UiDrawCall& draw) override;
  [[nodiscard]] ImageSmoothing smoothing() const override;
  [[nodiscard]] bool takesCursor() const override { return static_cast<bool>(cursor_); }
  void setCursor(std::optional<UiCursor> cursor) override { cursor_(std::move(cursor)); }

  // The cache the smoothed pictures are kept in between runs (Ui::setUpscaleCache).
  void setUpscaleCache(std::shared_ptr<const render::UpscaleCache> cache) {
    cache_ = std::move(cache);
  }

private:
  UiRenderer* renderer_;
  std::function<void(std::optional<UiCursor>)> cursor_;
  std::shared_ptr<const render::UpscaleCache> cache_;
};

} // namespace dwe::ui
