#include "glyphs/GlyphComposer.hpp"

#include <algorithm>
#include <utility>

#include "glyphs/ComposedGlyphTables.hpp"
#include "glyphs/ExtraGlyphTables.hpp"
#include "glyphs/GlyphShapes.hpp"

namespace dwe::ui {
namespace {

constexpr std::size_t ComposerAlphaByte = 3;

} // namespace

GlyphComposer::GlyphComposer(const assets::Image& atlas, int cellWidth, int cellHeight,
                             GlyphOf glyphOf)
    : atlas_{&atlas}, cellWidth_{cellWidth}, cellHeight_{cellHeight}, glyphOf_{std::move(glyphOf)} {
}

std::vector<ComposedGlyph> GlyphComposer::compose() {
  addAccented();
  addTurned();
  addJoined();
  addDrawn();
  return std::move(added_);
}

GlyphCell GlyphComposer::read(const BitmapGlyph& glyph) const {
  GlyphCell cell{cellWidth_, cellHeight_};
  for (int y = 0; y < cellHeight_; ++y) {
    for (int x = 0; x < cellWidth_; ++x) {
      const std::size_t at = ((static_cast<std::size_t>(glyph.y + y) * atlas_->width) +
                              static_cast<std::size_t>(glyph.x + x)) *
                             AtlasPixelBytes;
      cell.set(x, y, atlas_->pixels[at + ComposerAlphaByte] != std::byte{0});
    }
  }
  return cell;
}

bool GlyphComposer::missing(char32_t character) const {
  return glyphOf_(character) == nullptr &&
         std::ranges::none_of(
             added_, [&](const ComposedGlyph& added) { return added.character == character; });
}

void GlyphComposer::addAccented() {
  const auto add = [this](const glyph_tables::Accented& letter) {
    const BitmapGlyph* base = glyphOf_(letter.base);
    if (base == nullptr || !missing(letter.character)) {
      return;
    }
    GlyphCell cell = accented(read(*base), *letter.mark, base->advance);
    if (letter.second != nullptr) {
      cell = accented(std::move(cell), *letter.second, base->advance);
    }
    added_.push_back(
        {.character = letter.character, .cell = std::move(cell), .advance = base->advance});
  };
  std::ranges::for_each(glyph_tables::AccentedLetters, add);
  std::ranges::for_each(glyph_tables::CentralEuropeanLetters, add);
  std::ranges::for_each(glyph_tables::VietnameseLetters, add);
}

void GlyphComposer::addTurned() {
  for (const glyph_tables::Turned& sign : glyph_tables::TurnedSigns) {
    const BitmapGlyph* base = glyphOf_(sign.base);
    if (base != nullptr && missing(sign.character)) {
      added_.push_back({.character = sign.character,
                        .cell = turned(read(*base), sign.mirrored),
                        .advance = base->advance});
    }
  }
}

void GlyphComposer::addJoined() {
  for (const glyph_tables::Joined& letter : glyph_tables::JoinedLetters) {
    const BitmapGlyph* first = glyphOf_(letter.first);
    const BitmapGlyph* second = glyphOf_(letter.second);
    if (first == nullptr || second == nullptr || !missing(letter.character)) {
      continue;
    }
    if (auto both = joined(read(*first), first->advance, read(*second))) {
      added_.push_back(
          {.character = letter.character, .cell = std::move(both->first), .advance = both->second});
    }
  }
}

void GlyphComposer::addDrawn() {
  for (const glyph_tables::Drawn& sign : glyph_tables::DrawnSigns) {
    if (missing(sign.character)) {
      GlyphCell cell{cellWidth_, cellHeight_};
      draw(cell, sign.drawing, 0, sign.top);
      added_.push_back(
          {.character = sign.character, .cell = std::move(cell), .advance = sign.advance});
    }
  }
}

} // namespace dwe::ui
