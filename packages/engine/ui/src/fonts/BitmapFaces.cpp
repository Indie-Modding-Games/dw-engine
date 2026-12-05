#include "fonts/BitmapFaces.hpp"

#include <RmlUi/Core/MeshUtilities.h>
#include <RmlUi/Core/StringUtilities.h>

#include <algorithm>
#include <bit>
#include <cmath>
#include <iterator>
#include <utility>

namespace dwe::ui {
namespace {

// The underline is one pixel of the bitmap font thick, one pixel under the baseline.
constexpr int UnderlinePixels = 1;

// The lowercase letter whose height is the font's x-height.
constexpr char32_t XHeightLetter = U'x';

// How much past a whole multiple the bitmap font's scale may fall and still round down to it: a
// window a few pixels smaller than the design height draws at the design's scale.
constexpr double ScaleSlack = 0.1;

// How many times larger than its atlas the bitmap font draws at a font size, with `dpRatio`
// pixels per dp: a whole multiple, so each atlas pixel is a square of screen pixels and stays
// crisp. At the design height (one pixel per dp) it is the multiple nearest to the size over the
// cell height, as the boxes were laid out for; at any other height that multiple grows with the
// window, rounded down, so the text never grows faster than its box. Rounding the size at each
// height instead drew texts up to half a cell larger than at the design height and pushed them
// out of their boxes (at 1920x1080, 36dp is 54 pixels: 5 times the 11-pixel cell where the boxes
// grew 4.5 times).
int bitmapScale(int size, int cellHeight, float dpRatio) {
  const double ratio = dpRatio > 0.0F ? dpRatio : 1.0;
  const long design = std::max(1L, std::lround(static_cast<double>(size) / ratio / cellHeight));
  return std::max(1, static_cast<int>(static_cast<double>(design) * ratio + ScaleSlack));
}

Rml::Span<const Rml::byte> bytesOf(const assets::Image& image) {
  return {reinterpret_cast<const Rml::byte*>(image.pixels.data()), image.pixels.size()};
}

Rml::FontMetrics bitmapMetrics(const BitmapFont& font, int size, int scale) {
  const int baseline = font.baseline();
  const BitmapGlyph* letter = font.glyph(XHeightLetter);
  const int xHeight = letter != nullptr ? baseline - font.inkTop(*letter) : baseline;
  return Rml::FontMetrics{
      .size = size,
      .ascent = static_cast<float>(baseline * scale),
      .descent = static_cast<float>((font.cellHeight() - baseline) * scale),
      .line_spacing = static_cast<float>(font.cellHeight() * scale),
      .x_height = static_cast<float>(xHeight * scale),
      .underline_position = static_cast<float>(UnderlinePixels * scale),
      .underline_thickness = static_cast<float>(UnderlinePixels * scale),
      .has_ellipsis = false,
  };
}

// A run's width and drawing. `previousAdvance` is the advance of the bitmap glyph before the
// run, in atlas pixels (0 for none), and comes back as the last one's.
float bitmapRunWidth(const BitmapFace& face, Rml::StringView run, float letterSpacing,
                     int& previousAdvance) {
  float width = 0.0F;
  for (Rml::StringIteratorU8 it{run}; it; ++it) {
    const auto character = static_cast<char32_t>(*it);
    const int advance =
        glyphAdvance(*face.font->glyph(character), character, face.dialogue, previousAdvance);
    width += static_cast<float>(advance * face.scale) + letterSpacing;
  }
  return width;
}

struct Pen {
  float x = 0.0F;
  float baseline = 0.0F;
  int previousAdvance = 0;
};

void addBitmapRun(const BitmapFace& face, Rml::StringView run, Rml::ColourbPremultiplied tint,
                  float letterSpacing, Pen& pen, Rml::Mesh& mesh) {
  const auto cellWidth = static_cast<float>(face.font->cellWidth() * face.scale);
  const auto cellHeight = static_cast<float>(face.font->cellHeight() * face.scale);
  const float top = pen.baseline - face.metrics.ascent;
  for (Rml::StringIteratorU8 it{run}; it; ++it) {
    const auto character = static_cast<char32_t>(*it);
    const BitmapGlyph& glyph = *face.font->glyph(character);
    const int advance = glyphAdvance(glyph, character, face.dialogue, pen.previousAdvance);
    if (!isSpace(character)) {
      const Rml::Vector2f cell{static_cast<float>(glyph.x * face.scale),
                               static_cast<float>(glyph.y * face.scale)};
      Rml::MeshUtilities::GenerateQuad(
          mesh, {std::round(pen.x), top}, {cellWidth, cellHeight}, tint, cell / face.atlasSize,
          (cell + Rml::Vector2f{cellWidth, cellHeight}) / face.atlasSize);
    }
    pen.x += static_cast<float>(advance * face.scale) + letterSpacing;
  }
}

Rml::CallbackTextureSource atlasTexture(assets::Image atlas, Rml::Vector2i atlasSize,
                                        std::function<void()> before) {
  return Rml::CallbackTextureSource{
      [atlas = std::move(atlas), atlasSize,
       before = std::move(before)](const Rml::CallbackTextureInterface& texture) {
        if (before) {
          before();
        }
        return texture.GenerateTexture(bytesOf(atlas), atlasSize);
      }};
}

Rml::StringView viewOf(const TextRun& run) {
  return {run.text.data(), run.text.data() + run.text.size()};
}

} // namespace

BitmapFaces::BitmapFaces(Rml::FontEngineInterface& engine, const OriginalLook& look,
                         std::optional<BitmapFont> font)
    : engine_{&engine}, look_{&look}, font_{std::move(font)} {}

Rml::FontFaceHandle BitmapFaces::faceHandle(bool dialogue, Rml::Style::FontStyle style,
                                            Rml::Style::FontWeight weight, int size) {
  const int scale = bitmapScale(size, font_->cellHeight(), dpRatio_);
  const auto same = [&](const std::unique_ptr<BitmapFace>& face) {
    return face->dialogue == dialogue && face->style == style && face->weight == weight &&
           face->size == size && face->scale == scale;
  };
  if (auto found = std::ranges::find_if(faces_, same); found != faces_.end()) {
    return std::bit_cast<Rml::FontFaceHandle>(found->get());
  }
  const Rml::FontFaceHandle fallback = fallbackHandle(style, weight, scale);
  if (fallback == 0) {
    return 0;
  }
  assets::Image atlas = font_->inkAtlas(scale);
  const Rml::Vector2i atlasSize{static_cast<int>(atlas.width), static_cast<int>(atlas.height)};
  faces_.push_back(std::make_unique<BitmapFace>(BitmapFace{
      .font = &*font_,
      .dialogue = dialogue,
      .style = style,
      .weight = weight,
      .size = size,
      .scale = scale,
      .fallback = fallback,
      .metrics = bitmapMetrics(*font_, size, scale),
      .atlasSize = Rml::Vector2f{atlasSize},
      .texture = atlasTexture(std::move(atlas), atlasSize, beforeAtlas_),
  }));
  return std::bit_cast<Rml::FontFaceHandle>(faces_.back().get());
}

Rml::FontFaceHandle BitmapFaces::fallbackHandle(Rml::Style::FontStyle style,
                                                Rml::Style::FontWeight weight, int scale) {
  const bool pixelFallback = !look_->fallbackFamily.empty() && look_->fallbackPixels > 0;
  const int fallbackSize =
      pixelFallback
          ? look_->fallbackPixels * scale
          : std::max(1,
                     static_cast<int>(std::lround(static_cast<float>(font_->cellHeight() * scale) *
                                                  look_->fallbackSize)));
  return engine_->GetFontFaceHandle(look_->fallbackFamily.empty() ? look_->modernFamily
                                                                  : look_->fallbackFamily,
                                    style, weight, fallbackSize);
}

const BitmapFace* BitmapFaces::face(Rml::FontFaceHandle handle) const {
  auto found = std::ranges::find_if(faces_, [handle](const auto& face) {
    return std::bit_cast<Rml::FontFaceHandle>(face.get()) == handle;
  });
  return found == faces_.end() ? nullptr : found->get();
}

int BitmapFaces::stringWidth(const BitmapFace& face, Rml::StringView string,
                             const Rml::TextShapingContext& shaping,
                             Rml::Character priorCharacter) {
  // RmlUi measures a line a word at a time, with the character before each word.
  const BitmapGlyph* prior = face.font->glyph(static_cast<char32_t>(priorCharacter));
  int previousAdvance =
      prior != nullptr && !isSpace(static_cast<char32_t>(priorCharacter)) ? prior->advance : 0;
  float width = 0.0F;
  for (const TextRun& run : face.font->splitRuns({string.begin(), string.size()})) {
    if (run.bitmap) {
      width += bitmapRunWidth(face, viewOf(run), shaping.letter_spacing, previousAdvance);
      continue;
    }
    width += static_cast<float>(
        engine_->GetStringWidth(face.fallback, viewOf(run), shaping, Rml::Character::Null));
    previousAdvance = 0;
  }
  return static_cast<int>(std::lround(width));
}

int BitmapFaces::generateString(Rml::RenderManager& renderManager, const BitmapFace& face,
                                Rml::FontEffectsHandle effectsHandle, Rml::StringView string,
                                Rml::Vector2f position, Rml::ColourbPremultiplied colour,
                                float opacity, const Rml::TextShapingContext& shaping,
                                Rml::TexturedMeshList& meshList) {
  // Whole pixels, so every atlas pixel covers whole screen pixels.
  const float startX = std::round(position.x);
  Pen pen{.x = startX, .baseline = std::round(position.y), .previousAdvance = 0};
  Rml::TexturedMesh glyphs{.mesh = {}, .texture = face.texture.GetTexture(renderManager)};
  for (const TextRun& run : face.font->splitRuns({string.begin(), string.size()})) {
    if (run.bitmap) {
      addBitmapRun(face, viewOf(run), colour * opacity, shaping.letter_spacing, pen, glyphs.mesh);
      continue;
    }
    pen.previousAdvance = 0;
    Rml::TexturedMeshList fallbackMeshes;
    pen.x += static_cast<float>(engine_->GenerateString(renderManager, face.fallback, effectsHandle,
                                                        viewOf(run), {pen.x, pen.baseline}, colour,
                                                        opacity, shaping, fallbackMeshes));
    std::ranges::move(fallbackMeshes, std::back_inserter(meshList));
  }
  if (glyphs.mesh) {
    meshList.push_back(std::move(glyphs));
  }
  return static_cast<int>(std::lround(pen.x - startX));
}

} // namespace dwe::ui
