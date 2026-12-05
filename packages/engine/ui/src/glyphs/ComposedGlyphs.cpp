#include <BitmapFont.hpp>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <utility>
#include <vector>

#include "glyphs/GlyphComposer.hpp"

namespace dwe::ui {
namespace {

constexpr std::byte Opaque{0xFF};

// Characters drawn with another one's glyph: the curly quotes the original only has closing, and
// the dashes and minus as its hyphen.
struct Alias {
  char32_t character;
  char32_t glyph;
};

constexpr std::array Aliases{
    Alias{.character = U'“', .glyph = U'”'}, Alias{.character = U'‘', .glyph = U'’'},
    Alias{.character = U'−', .glyph = U'-'}, Alias{.character = U'–', .glyph = U'-'},
    Alias{.character = U'—', .glyph = U'-'},
};

// The atlas with `rows` rows of empty cells under its own, at least `columns` cells wide.
assets::Image grownAtlas(const assets::Image& atlas, int columns, int rows, int cellWidth,
                         int cellHeight) {
  const std::uint32_t width =
      std::max(atlas.width, static_cast<std::uint32_t>(columns * cellWidth));
  assets::Image grown{.width = width,
                      .height = atlas.height + static_cast<std::uint32_t>(rows * cellHeight),
                      .pixels = {}};
  grown.pixels.resize(std::size_t{grown.width} * grown.height * AtlasPixelBytes);
  for (std::uint32_t y = 0; y < atlas.height; ++y) {
    std::ranges::copy_n(atlas.pixels.begin() + static_cast<std::ptrdiff_t>(
                                                   std::size_t{y} * atlas.width * AtlasPixelBytes),
                        static_cast<std::ptrdiff_t>(std::size_t{atlas.width} * AtlasPixelBytes),
                        grown.pixels.begin() + static_cast<std::ptrdiff_t>(
                                                   std::size_t{y} * grown.width * AtlasPixelBytes));
  }
  return grown;
}

void stampCell(assets::Image& atlas, const GlyphCell& cell, const BitmapGlyph& glyph) {
  for (int y = 0; y < cell.height(); ++y) {
    for (int x = 0; x < cell.width(); ++x) {
      if (!cell.at(x, y)) {
        continue;
      }
      const std::size_t at = ((static_cast<std::size_t>(glyph.y + y) * atlas.width) +
                              static_cast<std::size_t>(glyph.x + x)) *
                             AtlasPixelBytes;
      std::fill_n(atlas.pixels.begin() + static_cast<std::ptrdiff_t>(at), AtlasPixelBytes, Opaque);
    }
  }
}

} // namespace

// The new cells go in rows under the atlas's, as many to a row as the atlas is wide.
void BitmapFont::addComposedGlyphs() {
  const std::vector<ComposedGlyph> added = GlyphComposer{
      atlas_, cellWidth_, cellHeight_, [this](char32_t character) {
        return glyph(character);
      }}.compose();
  if (!added.empty()) {
    const int columns = std::max(1, static_cast<int>(atlas_.width) / cellWidth_);
    const int firstRow = static_cast<int>(atlas_.height);
    const int rows = (static_cast<int>(added.size()) + columns - 1) / columns;
    assets::Image grown = grownAtlas(atlas_, columns, rows, cellWidth_, cellHeight_);
    for (std::size_t index = 0; index < added.size(); ++index) {
      const BitmapGlyph glyph{
          .x = static_cast<int>(index % static_cast<std::size_t>(columns)) * cellWidth_,
          .y = firstRow +
               (static_cast<int>(index / static_cast<std::size_t>(columns)) * cellHeight_),
          .advance = added[index].advance};
      stampCell(grown, added[index].cell, glyph);
      glyphs_.try_emplace(added[index].character, glyph);
    }
    atlas_ = std::move(grown);
  }
  for (const Alias& alias : Aliases) {
    if (const BitmapGlyph* target = glyph(alias.glyph); target != nullptr) {
      glyphs_.try_emplace(alias.character, *target);
    }
  }
}

} // namespace dwe::ui
