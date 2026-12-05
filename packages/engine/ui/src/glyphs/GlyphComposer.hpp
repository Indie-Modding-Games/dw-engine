#pragma once

#include <AssetsImage.hpp>
#include <BitmapFont.hpp>

#include <cstddef>
#include <functional>
#include <vector>

#include "glyphs/GlyphCell.hpp"

namespace dwe::ui {

// The bytes of one atlas pixel (RGBA).
inline constexpr std::size_t AtlasPixelBytes = 4;

struct ComposedGlyph {
  char32_t character;
  GlyphCell cell;
  int advance;
};

// The letters and signs the original's bitmap font lacks, composed in its own pixel style: an
// accented letter is the font's base letter with a mark drawn over (or under) it, ¡ and ¿ are its
// ! and ? turned over, the small ligatures (æ, œ) join two of its letters on a shared stroke and a
// few signs («, », º, ª, …, ·, ß, the low and single quotes) are small drawings of our own. The
// base glyphs are read from the atlas the player's copy gives.
class GlyphComposer {
public:
  using GlyphOf = std::function<const BitmapGlyph*(char32_t)>;

  GlyphComposer(const assets::Image& atlas, int cellWidth, int cellHeight, GlyphOf glyphOf);

  // Every glyph the font lacks that can be composed, each once.
  [[nodiscard]] std::vector<ComposedGlyph> compose();

private:
  [[nodiscard]] GlyphCell read(const BitmapGlyph& glyph) const;
  [[nodiscard]] bool missing(char32_t character) const;
  void addAccented();
  void addTurned();
  void addJoined();
  void addDrawn();

  const assets::Image* atlas_;
  int cellWidth_;
  int cellHeight_;
  GlyphOf glyphOf_;
  std::vector<ComposedGlyph> added_;
};

} // namespace dwe::ui
