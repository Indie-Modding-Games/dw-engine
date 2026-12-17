#include <BitmapFont.hpp>
#include <CoreYaml.hpp>
#include <YamlReader.hpp>

#include <RmlUi/Core/StringUtilities.h>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <utility>

#include "messages.hpp"

namespace dwe::ui {
namespace {

constexpr std::size_t RgbaBytes = 4;
constexpr std::size_t FontAlphaByte = 3;
constexpr std::byte FontOpaque{0xFF};

// The one character a meta string holds, or nothing.
std::optional<char32_t> singleCharacter(std::string_view text) {
  if (text.empty()) {
    return std::nullopt;
  }
  const char* begin = text.data();
  const char* end = begin + text.size();
  const Rml::Character character = Rml::StringUtilities::ToCharacter(begin, end);
  if (character == Rml::Character::Null ||
      Rml::StringUtilities::BytesUTF8(character) != text.size()) {
    return std::nullopt;
  }
  return static_cast<char32_t>(character);
}

bool isInk(const assets::Image& atlas, std::size_t x, std::size_t y) {
  return atlas.pixels[(((y * atlas.width) + x) * RgbaBytes) + FontAlphaByte] != std::byte{0};
}

// Whether the pixel at (column, row) of glyph's cell is ink.
bool isGlyphInk(const assets::Image& atlas, const BitmapGlyph& glyph, int column, int row) {
  return isInk(atlas, static_cast<std::size_t>(glyph.x) + static_cast<std::size_t>(column),
               static_cast<std::size_t>(glyph.y) + static_cast<std::size_t>(row));
}

// Adds the characters a glyph answers to: its character and its ASCII equivalent, each when
// present.
void addCharacters(assets::YamlReader& reader, const core::YamlNode& entry,
                   const BitmapGlyph& glyph, std::map<char32_t, BitmapGlyph>& glyphs) {
  for (std::string_view key : {"character", "ascii"}) {
    const core::YamlNode* node = entry.find(key);
    if (node == nullptr || assets::YamlReader::isNull(*node)) {
      continue;
    }
    const auto character = singleCharacter(reader.text(*node));
    if (!character) {
      reader.fail(*node, messages::NotOneCharacter);
      continue;
    }
    glyphs.try_emplace(*character, glyph);
  }
}

// Reads a list of glyphs into `glyphs`, each checked against the atlas.
void readGlyphs(assets::YamlReader& reader, std::span<const core::YamlNode> entries,
                const assets::Image& atlas, int cellWidth, int cellHeight,
                std::map<char32_t, BitmapGlyph>& glyphs) {
  for (const core::YamlNode& entry : entries) {
    const BitmapGlyph glyph{.x = reader.integer<int>(reader.field(entry, "x")),
                            .y = reader.integer<int>(reader.field(entry, "y")),
                            .advance = reader.integer<int>(reader.field(entry, "width"))};
    const bool inside = glyph.x >= 0 && glyph.y >= 0 && glyph.advance >= 0 &&
                        std::cmp_less_equal(glyph.x + cellWidth, atlas.width) &&
                        std::cmp_less_equal(glyph.y + cellHeight, atlas.height);
    if (reader.ok() && !inside) {
      reader.fail(entry, messages::GlyphOutsideAtlas);
    }
    addCharacters(reader, entry, glyph, glyphs);
  }
}

// The characters of a UTF-8 text.
std::vector<char32_t> charactersOf(std::string_view text) {
  std::vector<char32_t> characters;
  for (Rml::StringIteratorU8 it{text.data(), text.data(), text.data() + text.size()}; it; ++it) {
    characters.push_back(static_cast<char32_t>(*it));
  }
  return characters;
}

// Reads the kerning groups: every glyph of `left` before every one of `right` moves `delta`; the
// first group that names a pair decides.
void readKerning(assets::YamlReader& reader, const core::YamlNode& tree,
                 std::map<std::pair<char32_t, char32_t>, int>& kerning) {
  const core::YamlNode* groups = tree.find("kerning");
  if (groups == nullptr) {
    return;
  }
  for (const core::YamlNode& group : reader.sequence(*groups, "kerning")) {
    const std::string lefts = reader.text(reader.field(group, "left"));
    const std::string rights = reader.text(reader.field(group, "right"));
    const int delta = reader.integer<int>(reader.field(group, "delta"));
    for (const char32_t left : charactersOf(lefts)) {
      for (const char32_t right : charactersOf(rights)) {
        kerning.try_emplace({left, right}, delta);
      }
    }
  }
}

} // namespace

bool isSpace(char32_t character) {
  return character == U' ' || character == U'\u3000';
}

int glyphAdvance(const BitmapGlyph& glyph, char32_t character, bool dialogue,
                 int& previousAdvance) {
  if (isSpace(character)) {
    return dialogue && previousAdvance > 0 ? previousAdvance : glyph.advance;
  }
  previousAdvance = glyph.advance;
  return glyph.advance;
}

core::Result<BitmapFont> BitmapFont::parse(std::string_view meta, assets::Image atlas,
                                           int baseline) {
  auto tree = core::parseYaml(meta);
  if (!tree) {
    return std::unexpected{tree.error()};
  }
  assets::YamlReader reader;
  BitmapFont font;
  font.cellWidth_ = reader.integer<int>(reader.field(*tree, "cell_width"));
  font.cellHeight_ = reader.integer<int>(reader.field(*tree, "cell_height"));
  font.baseline_ = baseline;
  if (reader.ok() && (font.cellWidth_ < 1 || font.cellHeight_ < 1)) {
    reader.fail(*tree, messages::CellSizeTooSmall);
  }
  if (atlas.pixels.size() != std::size_t{atlas.width} * atlas.height * RgbaBytes) {
    reader.fail(*tree, messages::AtlasPixelsMismatch);
  }
  if (reader.ok() && (baseline < 1 || baseline > font.cellHeight_)) {
    reader.fail(*tree, messages::BaselineOutsideCell);
  }
  readGlyphs(reader, reader.sequence(reader.field(*tree, "glyphs"), "glyphs"), atlas,
             font.cellWidth_, font.cellHeight_, font.glyphs_);
  if (const core::YamlNode* condensed = tree->find("condensed")) {
    readGlyphs(reader, reader.sequence(*condensed, "condensed"), atlas, font.cellWidth_,
               font.cellHeight_, font.extras_.condensed);
  }
  readKerning(reader, *tree, font.extras_.kerning);
  if (const core::YamlNode* fixed = tree->find("fixed_space")) {
    font.extras_.fixedSpace = reader.boolean(*fixed);
  }
  font.atlas_ = std::move(atlas);
  if (reader.ok()) {
    font.addComposedGlyphs();
    font.trimBlankAfterInk();
  }
  return reader.finish(std::move(font), messages::BitmapFontContext);
}

const BitmapGlyph* BitmapFont::glyph(char32_t character, bool condensed) const {
  if (condensed) {
    if (auto narrow = extras_.condensed.find(character); narrow != extras_.condensed.end()) {
      return &narrow->second;
    }
  }
  auto found = glyphs_.find(character);
  return found == glyphs_.end() ? nullptr : &found->second;
}

int BitmapExtras::kern(char32_t left, char32_t right) const {
  auto found = kerning.find({left, right});
  return found == kerning.end() ? 0 : found->second;
}

std::vector<TextRun> BitmapFont::splitRuns(std::string_view text) const {
  std::vector<TextRun> runs;
  std::size_t runStart = 0;
  bool runBitmap = false;
  for (Rml::StringIteratorU8 it{text.data(), text.data(), text.data() + text.size()}; it; ++it) {
    const auto offset = static_cast<std::size_t>(it.offset());
    const bool bitmap = glyph(static_cast<char32_t>(*it)) != nullptr;
    if (offset == 0) {
      runBitmap = bitmap;
    } else if (bitmap != runBitmap) {
      runs.push_back({.text = text.substr(runStart, offset - runStart), .bitmap = runBitmap});
      runStart = offset;
      runBitmap = bitmap;
    }
  }
  if (runStart < text.size()) {
    runs.push_back({.text = text.substr(runStart), .bitmap = runBitmap});
  }
  return runs;
}

int BitmapFont::inkTop(const BitmapGlyph& glyph) const {
  for (int row = 0; row < cellHeight_; ++row) {
    for (int column = 0; column < cellWidth_; ++column) {
      if (isGlyphInk(atlas_, glyph, column, row)) {
        return row;
      }
    }
  }
  return cellHeight_;
}

int BitmapFont::inkRight(const BitmapGlyph& glyph) const {
  for (int column = cellWidth_ - 1; column >= 0; --column) {
    for (int row = 0; row < cellHeight_; ++row) {
      if (isGlyphInk(atlas_, glyph, column, row)) {
        return column;
      }
    }
  }
  return -1;
}

void BitmapFont::trimBlankAfterInk() {
  const auto isDigit = [](char32_t character) {
    return (character >= U'0' && character <= U'9') || (character >= U'０' && character <= U'９');
  };
  for (auto& [character, glyph] : glyphs_) {
    const int right = inkRight(glyph);
    if (right >= 0 && !isDigit(character)) {
      glyph.advance = std::min(glyph.advance, right + 1 + MaxBlankAfterInk);
    }
  }
}

assets::Image BitmapFont::inkAtlas(int scale) const {
  const auto factor = static_cast<std::size_t>(std::max(scale, 1));
  assets::Image ink{.width = static_cast<std::uint32_t>(atlas_.width * factor),
                    .height = static_cast<std::uint32_t>(atlas_.height * factor),
                    .pixels = {}};
  ink.pixels.resize(std::size_t{ink.width} * ink.height * RgbaBytes);
  for (std::size_t y = 0; y < ink.height; ++y) {
    for (std::size_t x = 0; x < ink.width; ++x) {
      if (isInk(atlas_, x / factor, y / factor)) {
        const std::size_t at = ((y * ink.width) + x) * RgbaBytes;
        std::fill_n(ink.pixels.begin() + static_cast<std::ptrdiff_t>(at), RgbaBytes, FontOpaque);
      }
    }
  }
  return ink;
}

} // namespace dwe::ui
