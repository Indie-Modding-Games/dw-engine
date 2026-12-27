#pragma once

#include <AssetsImage.hpp>
#include <CoreError.hpp>

#include <cstddef>
#include <map>
#include <string_view>
#include <utility>
#include <vector>

namespace dwe::ui {

// A glyph of a bitmap font: the top left of its cell in the atlas and how far it advances, in atlas
// pixels.
struct BitmapGlyph {
  int x = 0;
  int y = 0;
  int advance = 0;
};

// A piece of text drawn by one font: the bitmap font, or the fallback font for characters the
// bitmap font lacks.
struct TextRun {
  std::string_view text;
  bool bitmap = false;
};

// The original leaves 4 after the j, the 1 and the narrow capitals, which reads as a space.
inline constexpr int MaxBlankAfterInk = 3;

// Whether a character is a space: the ASCII one or the full-width one the original's text uses.
[[nodiscard]] bool isSpace(char32_t character);

// How far a glyph moves the pen, in atlas pixels. With `dialogue` (the script's textboxes) a space
// moves it as far as the glyph before it did (script_textbox.c: drawString2 clears a space's cell
// but keeps the previous glyph's advance), or by its own advance with none before it.
// `previousAdvance` is the last glyph's that was not a space (0 for none), and is updated.
[[nodiscard]] int glyphAdvance(const BitmapGlyph& glyph, char32_t character, bool dialogue,
                               int& previousAdvance);

// What a proportional font's meta adds: narrower glyphs for names too wide for their field
// (`condensed`), kerning pairs (`kerning`) and whether a space advances by its own glyph in the
// script's textboxes too (`fixed_space`), instead of the glyph's before it.
struct BitmapExtras {
  std::map<char32_t, BitmapGlyph> condensed;
  std::map<std::pair<char32_t, char32_t>, int> kerning;
  bool fixedSpace = false;

  // How many atlas pixels a glyph of `right` moves when drawn right after one of `left` (0 for a
  // pair the meta does not name).
  [[nodiscard]] int kern(char32_t left, char32_t right) const;
};

// The clear pixels between two cells of BitmapFont::inkAtlas.
inline constexpr int InkGap = 2;

// Where a column or a row of a font's atlas starts in its ink atlas; `cell` is the cell's size that
// way.
[[nodiscard]] constexpr int inkPlace(int at, int cell, int scale) {
  return (at * scale) + (at / cell * InkGap);
}

// A bitmap font as dwx extracts the original's (docs/formats/texts.md): an atlas of equal
// cells, where ink is any pixel that is not transparent, and its glyphs by Unicode character.
class BitmapFont {
public:
  // Reads the font from its meta (font/main_meta.yaml, font/proportional_meta.yaml) and atlas
  // (font/main.png, font/proportional.png, decoded). A glyph answers to its character and to the
  // ASCII character it stands for ("Ａ" and "A"). The letters and signs the font lacks (á, Ñ, ¿,
  // «...) are composed from its own glyphs and drawn into the atlas (glyphs/GlyphComposer.hpp).
  // Fails on a meta without the cell size or the glyph list, on a glyph outside the atlas, and on a
  // baseline outside a cell.
  static core::Result<BitmapFont> parse(std::string_view meta, assets::Image atlas, int baseline);

  // The glyph of a character, or nullptr when the font lacks it. `condensed` asks for the narrower
  // glyph a name too wide for its field draws with (the meta's `condensed`), or the character's own
  // glyph when it has none.
  [[nodiscard]] const BitmapGlyph* glyph(char32_t character, bool condensed = false) const;

  // What a proportional font's meta adds (BitmapExtras).
  [[nodiscard]] const BitmapExtras& extras() const { return extras_; }

  // Adds the characters this font lacks with `other`'s glyphs, their cells copied under this
  // atlas's. Both fonts must share the cell size.
  void addMissingFrom(const BitmapFont& other);

  // Splits UTF-8 text into runs the font draws and runs it lacks, in order. Invalid UTF-8 goes to
  // the fallback.
  [[nodiscard]] std::vector<TextRun> splitRuns(std::string_view text) const;

  // The atlas with its ink as opaque white and the rest transparent, each pixel repeated `scale`
  // times in both directions so that it is drawn one texel per pixel (premultiplied RGBA). Its
  // cells stand InkGap pixels apart, so that a line squeezed to fit its box shows nothing of the
  // next cell.
  [[nodiscard]] assets::Image inkAtlas(int scale) const;

  // The first row of a glyph's cell with ink, or the cell height for a glyph without ink.
  [[nodiscard]] int inkTop(const BitmapGlyph& glyph) const;

  // The last column of a glyph's cell with ink, or -1 for a glyph without ink.
  [[nodiscard]] int inkRight(const BitmapGlyph& glyph) const;

  // The number of characters the font answers to.
  [[nodiscard]] std::size_t characterCount() const { return glyphs_.size(); }

  [[nodiscard]] int cellWidth() const { return cellWidth_; }
  [[nodiscard]] int cellHeight() const { return cellHeight_; }
  [[nodiscard]] int baseline() const { return baseline_; }

private:
  // Adds the composed glyphs whose base glyphs the font has, in new cells under the atlas's.
  void addComposedGlyphs();

  // Digits keep their advance so numbers line up in columns.
  void trimBlankAfterInk();

  assets::Image atlas_;
  int cellWidth_ = 0;
  int cellHeight_ = 0;
  int baseline_ = 0;
  std::map<char32_t, BitmapGlyph> glyphs_;
  BitmapExtras extras_;
};

} // namespace dwe::ui
