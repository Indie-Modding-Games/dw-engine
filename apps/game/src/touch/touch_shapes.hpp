#pragma once

#include <CoreError.hpp>
#include <Renderer.hpp>

#include "touch_glyphs.hpp"

namespace dwe::app::touch {

[[nodiscard]] core::Result<TouchGlyphs> makeTouchGlyphs(render::Renderer& renderer);

} // namespace dwe::app::touch
