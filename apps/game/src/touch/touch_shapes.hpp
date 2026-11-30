#pragma once

#include <dwe/core/error.hpp>
#include <dwe/render/renderer.hpp>

#include "touch_glyphs.hpp"

namespace dwe::app::touch {

[[nodiscard]] core::Result<TouchGlyphs> makeTouchGlyphs(render::Renderer& renderer);

} // namespace dwe::app::touch
