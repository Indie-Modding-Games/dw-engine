#include <SignFont.hpp>

#include <ft2build.h>
#include FT_FREETYPE_H

#include <algorithm>
#include <climits>
#include <cmath>
#include <format>
#include <optional>
#include <span>
#include <utility>

namespace dwe::signs {
namespace {

// FreeType's 26.6 fixed point.
constexpr float FixedOne = 64.0F;
constexpr char32_t Replacement = 0xFFFD;

// A glyph's bitmap placed on the line.
struct PlacedGlyph {
  std::int32_t left = 0;
  std::int32_t top = 0;
  std::int32_t width = 0;
  std::int32_t height = 0;
  std::vector<float> values;
};

// A letter's glyph in the face that has it; index 0 when none has it.
struct GlyphRef {
  FT_Face face = nullptr;
  FT_UInt index = 0;
};

// Where the next glyph goes on the baseline, and the glyph before it for kerning.
struct Pen {
  float x = 0.0F;
  FT_UInt previous = 0;
  FT_Face previousFace = nullptr;

  // Moves the pen by the kerning between the last glyph and this one, when both come from the
  // same face.
  void kern(const GlyphRef& glyph) {
    if (glyph.face != previousFace) {
      previous = 0;
      previousFace = glyph.face;
    }
    FT_Vector delta{};
    if (FT_HAS_KERNING(glyph.face) && previous != 0 &&
        FT_Get_Kerning(glyph.face, previous, glyph.index, FT_KERNING_UNFITTED, &delta) == 0) {
      x += static_cast<float>(delta.x) / FixedOne;
    }
    previous = glyph.index;
  }
};

bool setFaceSize(FT_Face face, float pixelSize) {
  const auto size = static_cast<FT_F26Dot6>(std::lround(pixelSize * FixedOne));
  return FT_Set_Char_Size(face, 0, std::max<FT_F26Dot6>(size, 1), 72, 72) == 0;
}

// The letter's glyph in the main face, or else in the first fallback that has it, sized to match.
GlyphRef findGlyph(FT_Face main, std::span<const FT_Face> fallbacks, char32_t codePoint,
                   float pixelSize) {
  if (const FT_UInt index = FT_Get_Char_Index(main, codePoint); index != 0) {
    return {.face = main, .index = index};
  }
  for (const FT_Face fallback : fallbacks) {
    if (const FT_UInt found = FT_Get_Char_Index(fallback, codePoint);
        found != 0 && setFaceSize(fallback, pixelSize)) {
      return {.face = fallback, .index = found};
    }
  }
  return {};
}

// The rendered glyph of a slot as coverage at the pen, if it has a grey bitmap.
std::optional<PlacedGlyph> placeGlyph(const FT_GlyphSlotRec& slot, float pen) {
  const FT_Bitmap& bitmap = slot.bitmap;
  if (bitmap.pixel_mode != FT_PIXEL_MODE_GRAY || bitmap.width == 0 || bitmap.rows == 0) {
    return std::nullopt;
  }
  PlacedGlyph placed{
      .left = static_cast<std::int32_t>(std::lround(pen)) + slot.bitmap_left,
      .top = -slot.bitmap_top,
      .width = static_cast<std::int32_t>(bitmap.width),
      .height = static_cast<std::int32_t>(bitmap.rows),
      .values = {},
  };
  placed.values.resize(static_cast<std::size_t>(placed.width) *
                       static_cast<std::size_t>(placed.height));
  const float levels = static_cast<float>(std::max(bitmap.num_grays - 1, 1));
  for (std::int32_t row = 0; row < placed.height; ++row) {
    const unsigned char* source = bitmap.buffer + (static_cast<std::ptrdiff_t>(row) * bitmap.pitch);
    for (std::int32_t column = 0; column < placed.width; ++column) {
      placed.values[(static_cast<std::size_t>(row) * static_cast<std::size_t>(placed.width)) +
                    static_cast<std::size_t>(column)] = static_cast<float>(source[column]) / levels;
    }
  }
  return placed;
}

// Adds a glyph's coverage to the line's ink, whose top left is at (left, top) on the line.
void addInk(Coverage& ink, const PlacedGlyph& glyph, std::int32_t left, std::int32_t top) {
  for (std::int32_t row = 0; row < glyph.height; ++row) {
    for (std::int32_t column = 0; column < glyph.width; ++column) {
      const auto x = static_cast<std::size_t>(glyph.left - left + column);
      const auto y = static_cast<std::size_t>(glyph.top - top + row);
      float& value = ink.values[(y * static_cast<std::size_t>(ink.width)) + x];
      value = std::min(
          1.0F,
          value +
              glyph.values[(static_cast<std::size_t>(row) * static_cast<std::size_t>(glyph.width)) +
                           static_cast<std::size_t>(column)]);
    }
  }
}

// Puts the glyphs together in the line's ink, as tight as their bitmaps, and places the pen's
// start in it.
void inkLine(std::span<const PlacedGlyph> glyphs, TextLine& line) {
  std::int32_t left = INT_MAX;
  std::int32_t top = INT_MAX;
  std::int32_t right = INT_MIN;
  std::int32_t bottom = INT_MIN;
  for (const PlacedGlyph& glyph : glyphs) {
    left = std::min(left, glyph.left);
    top = std::min(top, glyph.top);
    right = std::max(right, glyph.left + glyph.width);
    bottom = std::max(bottom, glyph.top + glyph.height);
  }
  line.ink.width = right - left;
  line.ink.height = bottom - top;
  line.ink.values.assign(
      static_cast<std::size_t>(line.ink.width) * static_cast<std::size_t>(line.ink.height), 0.0F);
  for (const PlacedGlyph& glyph : glyphs) {
    addInk(line.ink, glyph, left, top);
  }
  line.originX = static_cast<float>(-left);
  line.baseline = static_cast<float>(-top);
}

} // namespace

struct SignFont::Face {
  std::vector<std::byte> file;
  FT_Library library = nullptr;
  FT_Face face = nullptr;

  Face() = default;
  Face(const Face&) = delete;
  Face& operator=(const Face&) = delete;
  Face(Face&&) = delete;
  Face& operator=(Face&&) = delete;
  ~Face() {
    if (face != nullptr) {
      FT_Done_Face(face);
    }
    if (library != nullptr) {
      FT_Done_FreeType(library);
    }
  }

  [[nodiscard]] bool setSize(float pixelSize) const { return setFaceSize(face, pixelSize); }
};

SignFont::SignFont(std::unique_ptr<Face> face) : face_(std::move(face)) {}
SignFont::SignFont(SignFont&&) noexcept = default;
SignFont& SignFont::operator=(SignFont&&) noexcept = default;
SignFont::~SignFont() = default;

core::Result<SignFont> SignFont::load(std::vector<std::byte> fontFile) {
  auto face = std::make_unique<Face>();
  face->file = std::move(fontFile);
  if (const FT_Error error = FT_Init_FreeType(&face->library); error != 0) {
    return core::fail(std::format("FreeType does not start (error {})", error));
  }
  if (const FT_Error error =
          FT_New_Memory_Face(face->library, reinterpret_cast<const FT_Byte*>(face->file.data()),
                             static_cast<FT_Long>(face->file.size()), 0, &face->face);
      error != 0) {
    face->face = nullptr;
    return core::fail(std::format("not a font FreeType reads (error {})", error));
  }
  if (!FT_IS_SCALABLE(face->face)) {
    return core::fail("the font has no outlines");
  }
  return SignFont{std::move(face)};
}

void SignFont::addFallback(SignFont fallback) {
  fallbacks_.push_back(std::move(fallback.face_));
  for (std::unique_ptr<Face>& face : fallback.fallbacks_) {
    fallbacks_.push_back(std::move(face));
  }
}

float SignFont::lineHeight(float pixelSize) const {
  if (!face_->setSize(pixelSize)) {
    return pixelSize;
  }
  return static_cast<float>(face_->face->size->metrics.height) / FixedOne;
}

TextLine SignFont::drawLine(std::string_view text, float pixelSize, float letterSpacing) const {
  TextLine line;
  if (!face_->setSize(pixelSize)) {
    return line;
  }
  std::vector<FT_Face> fallbacks;
  for (const std::unique_ptr<Face>& fallback : fallbacks_) {
    fallbacks.push_back(fallback->face);
  }
  std::vector<PlacedGlyph> glyphs;
  Pen pen;
  for (const char32_t codePoint : decodeUtf8(text)) {
    const GlyphRef glyph = findGlyph(face_->face, fallbacks, codePoint, pixelSize);
    if (glyph.index == 0) {
      ++line.missing;
      continue;
    }
    pen.kern(glyph);
    if (FT_Load_Glyph(glyph.face, glyph.index, FT_LOAD_RENDER | FT_LOAD_NO_HINTING) != 0) {
      continue;
    }
    if (auto placed = placeGlyph(*glyph.face->glyph, pen.x)) {
      glyphs.push_back(std::move(*placed));
    }
    pen.x += (static_cast<float>(glyph.face->glyph->advance.x) / FixedOne) + letterSpacing;
  }
  line.advance = std::max(pen.x - letterSpacing, 0.0F);
  if (!glyphs.empty()) {
    inkLine(glyphs, line);
  }
  return line;
}

std::vector<char32_t> decodeUtf8(std::string_view text) {
  std::vector<char32_t> codePoints;
  std::size_t at = 0;
  while (at < text.size()) {
    const auto lead = static_cast<unsigned char>(text[at]);
    std::size_t length = 0;
    char32_t value = 0;
    if (lead < 0x80U) {
      length = 1;
      value = lead;
    } else if ((lead & 0xE0U) == 0xC0U) {
      length = 2;
      value = lead & 0x1FU;
    } else if ((lead & 0xF0U) == 0xE0U) {
      length = 3;
      value = lead & 0x0FU;
    } else if ((lead & 0xF8U) == 0xF0U) {
      length = 4;
      value = lead & 0x07U;
    }
    bool valid = length != 0 && at + length <= text.size();
    for (std::size_t next = 1; valid && next < length; ++next) {
      const auto byte = static_cast<unsigned char>(text[at + next]);
      valid = (byte & 0xC0U) == 0x80U;
      value = (value << 6U) | (byte & 0x3FU);
    }
    if (!valid) {
      codePoints.push_back(Replacement);
      ++at;
      continue;
    }
    codePoints.push_back(value);
    at += length;
  }
  return codePoints;
}

} // namespace dwe::signs
