#include "weather/FieldMist.hpp"

#include <IndexedImage.hpp>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <span>

namespace dwe::app {

namespace {

// Where the back layer's left edges, the front layer's right edges and the rows' top edges stay:
// each moves one span (two screens) back when it reaches its limit (renderMist).
constexpr std::int32_t SpanX = 2 * MistLayers::ScreenWidth;
constexpr std::int32_t SpanY = 2 * MistLayers::ScreenHeight;
constexpr std::int32_t BackFirst = -0x1DF;
constexpr std::int32_t BackLimit = 0xA0;
constexpr std::int32_t FrontFirst = -0x9F;
constexpr std::int32_t FrontLimit = 0x1E0;
constexpr std::int32_t RowsFirst = -0x167;
constexpr std::int32_t RowsLimit = 0x78;
// The front layer moves cameraDelta * 12 / 10.
constexpr std::int32_t FrontSpeedNumerator = 12;
constexpr std::int32_t FrontSpeedDenominator = 10;

// One step back into [first, limit), as renderMist does: a single span each way, so a jump of more
// than a span (a new map's camera) takes a few frames to come back.
std::int16_t wrapOnce(std::int32_t value, std::int32_t first, std::int32_t limit,
                      std::int32_t span) {
  auto wrapped = static_cast<std::int16_t>(value);
  if (wrapped >= limit) {
    wrapped = static_cast<std::int16_t>(wrapped - span);
  }
  if (wrapped < first) {
    wrapped = static_cast<std::int16_t>(wrapped + span);
  }
  return wrapped;
}

// The VRAM column of the mist's texture page (GetTPage(0, mode, 0x2c0, 0)).
constexpr std::int32_t MistPageX = 0x2C0;

} // namespace

void MistLayers::frame(glm::ivec2 camera, bool evenFrame) {
  const auto deltaX = static_cast<std::int16_t>(previousCamera_.x - camera.x);
  const auto deltaY = static_cast<std::int16_t>(previousCamera_.y - camera.y);
  previousCamera_ = camera;

  const std::int32_t drift = evenFrame ? 1 : 0;
  backX_[0] = wrapOnce(backX_[0] + deltaX - drift, BackFirst, BackLimit, SpanX);
  backX_[1] = wrapOnce(backX_[0] + ScreenWidth, BackFirst, BackLimit, SpanX);

  // C's division truncates toward zero, as the original's.
  frontX_[0] = wrapOnce(
      frontX_[0] + static_cast<std::int16_t>(deltaX * FrontSpeedNumerator / FrontSpeedDenominator) +
          drift,
      FrontFirst, FrontLimit, SpanX);
  // The second edge is wrapped twice over, as the original does.
  frontX_[1] = wrapOnce(frontX_[0] + ScreenWidth, FrontFirst, FrontLimit, SpanX);
  frontX_[1] = wrapOnce(frontX_[1], FrontFirst, FrontLimit, SpanX);

  rowsY_[0] = wrapOnce(rowsY_[0] + deltaY, RowsFirst, RowsLimit, SpanY);
  rowsY_[1] = wrapOnce(rowsY_[0] + ScreenHeight, RowsFirst, RowsLimit, SpanY);
}

std::optional<assets::Image> mistImage(const assets::MapImages& images, std::int32_t palette) {
  const auto page = std::ranges::find_if(images.pages, [](const assets::MapTexturePage& candidate) {
    return candidate.bitsPerPixel == 4 && candidate.vramX == MistPageX;
  });
  const std::vector<assets::PaletteColor>* colors =
      palette < 0 ? nullptr
                  : assets::mapClutPalette(palette, images.pages, images.backgroundPalettes);
  if (page == images.pages.end() || colors == nullptr ||
      page->image.width < static_cast<std::uint32_t>(MistLayers::TexelsWide + 1) ||
      page->image.height < static_cast<std::uint32_t>(MistLayers::TexelsHigh)) {
    return std::nullopt;
  }
  // The rows the quads read; the page's other rows hold another picture.
  assets::IndexedImage picture{.width = page->image.width,
                               .height = static_cast<std::uint32_t>(MistLayers::TexelsHigh),
                               .indices = {},
                               .palette = {}};
  const auto texels = static_cast<std::size_t>(picture.width) * picture.height;
  picture.indices.assign(page->image.indices.begin(),
                         page->image.indices.begin() + static_cast<std::ptrdiff_t>(texels));
  return assets::applyPalette(picture, *colors);
}

namespace {

constexpr glm::vec2 Screen{MistLayers::ScreenWidth, MistLayers::ScreenHeight};
// The texels a quad spans: u 0 to 0xff of the page's 256, v 0 to 0xc8 of the picture's 200 rows.
constexpr glm::vec2 UvSpan{static_cast<float>(MistLayers::TexelsWide) / 256.0F, 1.0F};
constexpr glm::vec2 SoftUvSpan{1.0F, 1.0F};
constexpr float Tint = 128.0F;
// What grey air is multiplied by in the light of the day and of the night.
constexpr glm::vec3 DayAir{1.03F, 1.0F, 0.94F};
constexpr glm::vec3 NightAir{0.13F, 0.19F, 0.30F};

struct MistLayerLook {
  rhi::TextureId texture;
  float leftPhase = 0.0F;
  bool mirrored = false;
  float tint = 0.0F;
  float strength = 0.0F;
  bool soft = false;
  MistShare share{};
};

// The first left (or top) edge of a repetition at or before `from`, `phase` being one of them.
float firstEdge(float phase, float from, float period) {
  return phase + (std::floor((from - phase) / period) * period);
}

// The quad at `corner` cut to the area, with its texels cut alike.
void addMistQuad(std::vector<ScenePrim>& prims, const MistLayerLook& look, glm::vec2 corner,
                 glm::vec2 areaMin, glm::vec2 areaMax) {
  const glm::vec2 from = glm::max(corner, areaMin);
  const glm::vec2 to = glm::min(corner + Screen, areaMax);
  if (to.x <= from.x || to.y <= from.y) {
    return;
  }
  const glm::vec2 span = look.soft ? SoftUvSpan : UvSpan;
  glm::vec2 uvFrom = (from - corner) / Screen * span;
  glm::vec2 uvTo = (to - corner) / Screen * span;
  if (look.mirrored) {
    // The front layer's left corners read u 0xff and its right ones u 0.
    uvFrom.x = span.x - uvFrom.x;
    uvTo.x = span.x - uvTo.x;
  }
  ScenePrim prim{.shape = ScenePrim::Shape::Quad,
                 .texture = look.texture,
                 .blend = ScenePrimBlend::Additive,
                 .stpMask = true,
                 .sampler =
                     look.soft ? rhi::SamplerKind::LinearRepeat : rhi::SamplerKind::NearestClamp};
  setQuadCorners(prim, glm::vec4{0.0F, 0.0F, 0.0F, 1.0F}, from, to, uvFrom, uvTo);
  const glm::vec3 light{look.tint / Tint};
  if (look.share.added != glm::vec3{0.0F}) {
    prim.color = glm::vec4{light * look.share.added, look.strength};
    prims.push_back(prim);
  }
  if (look.share.screen != glm::vec3{0.0F}) {
    prim.color = glm::vec4{light * look.share.screen * look.strength, 1.0F};
    prim.blend = ScenePrimBlend::Screen;
    prims.push_back(prim);
  }
}

void addMistLayer(std::vector<ScenePrim>& prims, const MistLayerLook& look, float topPhase,
                  glm::vec2 areaMin, glm::vec2 areaMax) {
  const float top0 = firstEdge(topPhase, areaMin.y, Screen.y);
  const float left0 = firstEdge(look.leftPhase, areaMin.x, Screen.x);
  for (float top = top0; top < areaMax.y; top += Screen.y) {
    for (float left = left0; left < areaMax.x; left += Screen.x) {
      addMistQuad(prims, look, glm::vec2{left, top}, areaMin, areaMax);
    }
  }
}

} // namespace

MistShare mistShare(float grey, float night) {
  return {.added = glm::vec3{1.0F - grey} + (NightAir * grey * night),
          .screen = DayAir * grey * (1.0F - night)};
}

std::vector<ScenePrim> mistPrims(const MistLayers& layers, const MistTextures& textures,
                                 glm::vec2 shift, glm::vec2 areaMin, glm::vec2 areaMax) {
  std::vector<ScenePrim> prims;
  if (areaMax.x <= areaMin.x || areaMax.y <= areaMin.y) {
    return prims;
  }
  const float topPhase = static_cast<float>(layers.rowsY()[0]) + shift.y;
  // B + F at 0x50 for the front layer, B + F / 4 at 0x96 for the back one (GetTPage modes 1 and 3).
  constexpr float Whole = 1.0F;
  constexpr float Quarter = 0.25F;
  if (textures.front) {
    const float right = static_cast<float>(layers.frontX()[0]) + shift.x;
    addMistLayer(prims,
                 {.texture = *textures.front,
                  .leftPhase = right - Screen.x,
                  .mirrored = true,
                  .tint = MistLayers::FrontTint,
                  .strength = Whole,
                  .soft = textures.soft,
                  .share = textures.frontShare},
                 topPhase, areaMin, areaMax);
  }
  if (textures.back) {
    addMistLayer(prims,
                 {.texture = *textures.back,
                  .leftPhase = static_cast<float>(layers.backX()[0]) + shift.x,
                  .mirrored = false,
                  .tint = MistLayers::BackTint,
                  .strength = Quarter,
                  .soft = textures.soft,
                  .share = textures.backShare},
                 topPhase, areaMin, areaMax);
  }
  return prims;
}

} // namespace dwe::app
