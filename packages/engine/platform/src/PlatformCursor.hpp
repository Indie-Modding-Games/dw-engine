#pragma once

#include <CoreError.hpp>

#include <cstddef>
#include <span>

struct SDL_Cursor;

namespace dwe::platform {

// The window's pointer drawn from the current UI skin instead of the system's arrow. The skin's
// cursor replaces the OS arrow, so it stays on top of every document (modals included) without the
// UI stacking it. The Platform owns it (Platform::cursor()).
class ColorCursor {
public:
  ColorCursor() = default;
  ColorCursor(ColorCursor&& other) noexcept;
  ColorCursor& operator=(ColorCursor&& other) noexcept;
  ColorCursor(const ColorCursor&) = delete;
  ColorCursor& operator=(const ColorCursor&) = delete;
  ~ColorCursor() = default;

  // Installs an RGBA cursor of size (width, height), with the click point at (hotX, hotY) from the
  // top-left, as the window's pointer. `rgba` must be width*height*4 straight (not premultiplied)
  // bytes.
  core::Result<void> set(std::span<const std::byte> rgba, int width, int height, int hotX,
                         int hotY);

  // Returns the pointer to the system default arrow, undoing set.
  void clear();

  // Re-asserts the skin's cursor on the current window (a no-op if none is installed). The Windows
  // backend can drop the cached cursor on a window event (focus, resize, fullscreen), and
  // re-issuing the stored one each frame is a cheap way to keep the skin's cursor visible through
  // those transitions.
  void reapply() const;

  // Frees the installed cursor; the Platform calls it before SDL shuts down.
  void destroy();

private:
  SDL_Cursor* cursor_ = nullptr;
};

} // namespace dwe::platform
