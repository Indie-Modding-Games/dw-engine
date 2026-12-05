#include <PlatformCursor.hpp>

#include <SDL3/SDL.h>

#include <format>
#include <utility>
#include <vector>

namespace dwe::platform {

ColorCursor::ColorCursor(ColorCursor&& other) noexcept
    : cursor_{std::exchange(other.cursor_, nullptr)} {}

ColorCursor& ColorCursor::operator=(ColorCursor&& other) noexcept {
  std::swap(cursor_, other.cursor_);
  return *this;
}

core::Result<void> ColorCursor::set(std::span<const std::byte> rgba, int width, int height,
                                    int hotX, int hotY) {
  if (width <= 0 || height <= 0 ||
      rgba.size() < static_cast<std::size_t>(width) * static_cast<std::size_t>(height) * 4) {
    return core::fail("setColorCursor: bad cursor size or pixel count");
  }
  // SDL writes into the pixels a surface points at, so hand it a copy it never sees change.
  std::vector<std::byte> copy(rgba.begin(), rgba.end());
  SDL_Surface* surface =
      SDL_CreateSurfaceFrom(width, height, SDL_PIXELFORMAT_RGBA32, copy.data(), width * 4);
  if (surface == nullptr) {
    return core::fail(std::format("setColorCursor: SDL_CreateSurfaceFrom: {}", SDL_GetError()));
  }
  SDL_Cursor* cursor = SDL_CreateColorCursor(surface, hotX, hotY);
  SDL_DestroySurface(surface); // the pixels live in `copy`; the surface did not own them.
  if (cursor == nullptr) {
    return core::fail(std::format("setColorCursor: SDL_CreateColorCursor: {}", SDL_GetError()));
  }
  destroy();
  cursor_ = cursor;
  SDL_SetCursor(cursor_);
  SDL_ShowCursor();
  return {};
}

void ColorCursor::clear() {
  destroy();
  SDL_SetCursor(SDL_GetDefaultCursor()); // the system arrow again.
  SDL_ShowCursor();
}

void ColorCursor::reapply() const {
  if (cursor_ != nullptr) {
    SDL_SetCursor(cursor_);
  }
}

void ColorCursor::destroy() {
  if (cursor_ != nullptr) {
    SDL_DestroyCursor(cursor_);
    cursor_ = nullptr;
  }
}

} // namespace dwe::platform
