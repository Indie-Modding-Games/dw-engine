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

constexpr std::byte ComposedOpaque{0xFF};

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

// Room for `count` new cells in rows under an atlas's, as many to a row as the atlas is wide.
struct GrownCells {
  assets::Image atlas;
  int columns;
  int firstRow;
  int cellWidth;
  int cellHeight;

  [[nodiscard]] BitmapGlyph at(std::size_t index, int advance) const {
    const auto perRow = static_cast<std::size_t>(columns);
    return BitmapGlyph{.x = static_cast<int>(index % perRow) * cellWidth,
                       .y = firstRow + (static_cast<int>(index / perRow) * cellHeight),
                       .advance = advance};
  }
};

GrownCells growFor(const assets::Image& atlas, std::size_t count, int cellWidth, int cellHeight) {
  const int columns = std::max(1, static_cast<int>(atlas.width) / cellWidth);
  const int rows = (static_cast<int>(count) + columns - 1) / columns;
  return GrownCells{.atlas = grownAtlas(atlas, columns, rows, cellWidth, cellHeight),
                    .columns = columns,
                    .firstRow = static_cast<int>(atlas.height),
                    .cellWidth = cellWidth,
                    .cellHeight = cellHeight};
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
      std::fill_n(atlas.pixels.begin() + static_cast<std::ptrdiff_t>(at), AtlasPixelBytes,
                  ComposedOpaque);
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
    GrownCells cells = growFor(atlas_, added.size(), cellWidth_, cellHeight_);
    for (std::size_t index = 0; index < added.size(); ++index) {
      const BitmapGlyph glyph = cells.at(index, added[index].advance);
      stampCell(cells.atlas, added[index].cell, glyph);
      glyphs_.try_emplace(added[index].character, glyph);
    }
    atlas_ = std::move(cells.atlas);
  }
  for (const Alias& alias : Aliases) {
    if (const BitmapGlyph* target = glyph(alias.glyph); target != nullptr) {
      glyphs_.try_emplace(alias.character, *target);
    }
  }
}

void BitmapFont::addMissingFrom(const BitmapFont& other) {
  if (other.cellWidth_ != cellWidth_ || other.cellHeight_ != cellHeight_) {
    return;
  }
  std::vector<std::pair<char32_t, BitmapGlyph>> missing;
  for (const auto& [character, source] : other.glyphs_) {
    if (!glyphs_.contains(character)) {
      missing.emplace_back(character, source);
    }
  }
  if (missing.empty()) {
    return;
  }
  GrownCells cells = growFor(atlas_, missing.size(), cellWidth_, cellHeight_);
  const auto rowBytes = static_cast<std::ptrdiff_t>(std::size_t(cellWidth_) * AtlasPixelBytes);
  for (std::size_t index = 0; index < missing.size(); ++index) {
    const BitmapGlyph& source = missing[index].second;
    const BitmapGlyph glyph = cells.at(index, source.advance);
    for (int y = 0; y < cellHeight_; ++y) {
      const std::size_t from = ((static_cast<std::size_t>(source.y + y) * other.atlas_.width) +
                                static_cast<std::size_t>(source.x)) *
                               AtlasPixelBytes;
      const std::size_t to = ((static_cast<std::size_t>(glyph.y + y) * cells.atlas.width) +
                              static_cast<std::size_t>(glyph.x)) *
                             AtlasPixelBytes;
      std::ranges::copy_n(other.atlas_.pixels.begin() + static_cast<std::ptrdiff_t>(from), rowBytes,
                          cells.atlas.pixels.begin() + static_cast<std::ptrdiff_t>(to));
    }
    glyphs_.emplace(missing[index].first, glyph);
  }
  atlas_ = std::move(cells.atlas);
}

} // namespace dwe::ui
