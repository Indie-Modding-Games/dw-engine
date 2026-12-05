#pragma once

#include <cstdint>
#include <optional>
#include <utility>

#include "glyphs/GlyphCell.hpp"

namespace dwe::ui {

enum class MarkPlace : std::uint8_t { Above, Below };

// An accent's drawing and whether it goes over the letter or under it.
struct Mark {
  Drawing drawing;
  MarkPlace place = MarkPlace::Above;
};

// The base letter with the mark centred over its ink (or under it), one empty row between them. A
// letter too tall for that (the capitals) is squeezed down to its feet's row to make room.
[[nodiscard]] GlyphCell accented(GlyphCell cell, const Mark& mark, int advance);

// Two letters on one shared column, or nothing when they do not fit in the cell. The advance keeps
// the gap the first letter leaves after its ink.
[[nodiscard]] std::optional<std::pair<GlyphCell, int>>
joined(const GlyphCell& first, int firstAdvance, const GlyphCell& second);

// A sign upside down, and also mirrored when asked.
[[nodiscard]] GlyphCell turned(const GlyphCell& cell, bool mirrored);

} // namespace dwe::ui
