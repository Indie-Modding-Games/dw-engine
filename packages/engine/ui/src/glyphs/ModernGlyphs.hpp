#pragma once

#include <AssetsImage.hpp>
#include <CoreError.hpp>

#include <string_view>

namespace dwe::ui {

// A modern glyph (UiGlyphArt.hpp): the symbol alone, white on clear, 64 x 64 and smooth, 4 x 4
// samples a pixel.
[[nodiscard]] core::Result<assets::Image> modernGlyph(std::string_view symbol);

} // namespace dwe::ui
