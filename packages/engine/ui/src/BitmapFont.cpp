#include <BitmapFont.hpp>
#include <CoreYaml.hpp>
#include <YamlReader.hpp>

#include <algorithm>
#include <array>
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

constexpr unsigned char ContinuationMask = 0xC0U;
constexpr unsigned char ContinuationBits = 0x80U;
constexpr unsigned PayloadBits = 6U;
constexpr unsigned char PayloadMask = 0x3FU;

struct LeadByte {
  unsigned char mask;
  unsigned char bits;
  std::size_t length;
};

constexpr std::array<LeadByte, 3> LeadBytes{{{.mask = 0xE0U, .bits = 0xC0U, .length = 2},
                                             {.mask = 0xF0U, .bits = 0xE0U, .length = 3},
                                             {.mask = 0xF8U, .bits = 0xF0U, .length = 4}}};

bool isContinuation(char byte) {
  return (static_cast<unsigned char>(byte) & ContinuationMask) == ContinuationBits;
}

// The UTF-8 character that starts at `at`, U+0000 when its bytes are not one.
char32_t characterAt(std::string_view text, std::size_t at) {
  const auto lead = static_cast<unsigned char>(text[at]);
  if (lead < ContinuationBits) {
    return lead;
  }
  for (const LeadByte& form : LeadBytes) {
    if ((lead & form.mask) != form.bits) {
      continue;
    }
    if (text.size() - at < form.length) {
      return 0;
    }
    auto code = static_cast<char32_t>(lead & static_cast<unsigned char>(~form.mask));
    for (std::size_t index = 1; index < form.length; ++index) {
      const char byte = text[at + index];
      if (!isContinuation(byte)) {
        return 0;
      }
      code = (code << PayloadBits) | (static_cast<unsigned char>(byte) & PayloadMask);
    }
    return code;
  }
  return 0;
}

// The bytes UTF-8 spends on `character`, 0 past the last code point.
std::size_t bytesOf(char32_t character) {
  constexpr char32_t OneByte = 0x80;
  constexpr char32_t TwoBytes = 0x800;
  constexpr char32_t ThreeBytes = 0x10000;
  constexpr char32_t LastCodePoint = 0x10FFFF;
  if (character < OneByte) {
    return 1;
  }
  if (character < TwoBytes) {
    return 2;
  }
  if (character < ThreeBytes) {
    return 3;
  }
  return character <= LastCodePoint ? 4 : 0;
}

// Where the character after the one at `at` starts.
std::size_t nextCharacter(std::string_view text, std::size_t at) {
  ++at;
  while (at < text.size() && isContinuation(text[at])) {
    ++at;
  }
  return at;
}

// The one character a meta string holds, or nothing.
std::optional<char32_t> singleCharacter(std::string_view text) {
  if (text.empty()) {
    return std::nullopt;
  }
  const char32_t character = characterAt(text, 0);
  if (character == 0 || bytesOf(character) != text.size()) {
    return std::nullopt;
  }
  return character;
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
  for (std::size_t at = 0; at < text.size(); at = nextCharacter(text, at)) {
    characters.push_back(characterAt(text, at));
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
  for (std::size_t offset = 0; offset < text.size(); offset = nextCharacter(text, offset)) {
    const bool bitmap = glyph(characterAt(text, offset)) != nullptr;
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
  const int factor = std::max(scale, 1);
  const auto width = static_cast<int>(atlas_.width);
  const auto height = static_cast<int>(atlas_.height);
  assets::Image ink{.width = static_cast<std::uint32_t>(inkPlace(width, cellWidth_, factor)),
                    .height = static_cast<std::uint32_t>(inkPlace(height, cellHeight_, factor)),
                    .pixels = {}};
  ink.pixels.resize(std::size_t{ink.width} * ink.height * RgbaBytes);
  const auto block = static_cast<std::size_t>(factor);
  for (int y = 0; y < height; ++y) {
    for (int x = 0; x < width; ++x) {
      if (!isInk(atlas_, static_cast<std::size_t>(x), static_cast<std::size_t>(y))) {
        continue;
      }
      const auto left = static_cast<std::size_t>(inkPlace(x, cellWidth_, factor));
      const auto top = static_cast<std::size_t>(inkPlace(y, cellHeight_, factor));
      for (std::size_t row = top; row < top + block; ++row) {
        const std::size_t at = ((row * ink.width) + left) * RgbaBytes;
        std::fill_n(ink.pixels.begin() + static_cast<std::ptrdiff_t>(at), block * RgbaBytes,
                    FontOpaque);
      }
    }
  }
  return ink;
}

} // namespace dwe::ui
