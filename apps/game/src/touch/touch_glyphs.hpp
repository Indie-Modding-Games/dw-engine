#pragma once

#include <Renderer.hpp>

namespace dwe::app::touch {

// The shapes the buttons are drawn with, white on transparent, tinted when drawn.
struct TouchGlyphs {
  render::TextureId disc, ring, letterL, menu, back, refresh;
};

} // namespace dwe::app::touch
