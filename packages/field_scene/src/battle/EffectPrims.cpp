#include "battle/EffectPrims.hpp"

#include <AssetsImage.hpp>
#include <CoreLog.hpp>
#include <EffectRunner.hpp>
#include <MapCamera.hpp>
#include <MapImages.hpp>
#include <RhiTypes.hpp>
#include <ScenePrims.hpp>

#include <glm/mat4x4.hpp>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>
#include <glm/vec4.hpp>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <format>
#include <optional>
#include <string>
#include <tuple>
#include <variant>
#include <vector>

#include "battle/BattleSpace.hpp"
#include "battle/BattleVisualNumbers.hpp"
#include "battle/EffectSheets.hpp"
#include "battle/SceneEffect.hpp"
#include "battle/TechniqueEffects.hpp"
#include "scene/FieldCore.hpp"
#include "scene/TextureImages.hpp"

namespace dwe::app {

namespace {

using game::battle::EffectBlend;
using game::battle::EffectRibbon;
using game::battle::EffectScreenLine;
using game::battle::EffectScreenQuad;
using game::battle::EffectVector;
constexpr std::size_t EffectChannels = 4;
constexpr float FlatColorOne = 255.0F;
constexpr auto Opaque = std::byte{0xFF};
constexpr auto Clear = std::byte{0};
// The original's average mode (B/2 + F/2) and its quarter-added one (B + F/4).
constexpr float HalfAlpha = 0.5F;
constexpr float QuarterAlpha = 0.25F;
// BTL_RIBBON_UVS: a ribbon quad's texels, with the texture's third palette row (clut + 0x80).
constexpr std::array<glm::vec2, 4> RibbonTexels = {glm::vec2{104.0F, 0.0F}, glm::vec2{135.0F, 0.0F},
                                                   glm::vec2{104.0F, 31.0F},
                                                   glm::vec2{135.0F, 31.0F}};
constexpr std::int32_t RibbonClutRow = 2;
// A veil at least the original's screen is a whole-screen flash; a bright one (any channel at or
// above this, 255 is 1) lights the screen up.
constexpr std::int32_t ScreenWidth = 320;
constexpr std::int32_t ScreenHeight = 240;
constexpr std::int32_t BrightVeil = 160;
// A primitive's colour bytes, 128 is 1.
glm::vec3 colorOf(const EffectVector& color) {
  return glm::vec3{static_cast<float>(color.x), static_cast<float>(color.y),
                   static_cast<float>(color.z)} /
         ColorOne;
}
// An untextured primitive's colour bytes, 255 is 1.
glm::vec3 flatColorOf(const EffectVector& color) {
  return glm::vec3{static_cast<float>(color.x), static_cast<float>(color.y),
                   static_cast<float>(color.z)} /
         FlatColorOne;
}
// The pipeline and alpha that mix a quad's texels with STP as its blend does.
struct Mix {
  ScenePrimBlend blend = ScenePrimBlend::Alpha;
  float alpha = 1.0F;
};
Mix mixOf(EffectBlend blend) {
  switch (blend) {
  case EffectBlend::Average:
    return {.blend = ScenePrimBlend::Alpha, .alpha = HalfAlpha};
  case EffectBlend::Add:
    return {.blend = ScenePrimBlend::Additive};
  case EffectBlend::Subtract:
    return {.blend = ScenePrimBlend::Subtractive};
  case EffectBlend::AddQuarter:
    return {.blend = ScenePrimBlend::Additive, .alpha = QuarterAlpha};
  case EffectBlend::Opaque:
    break;
  }
  return {};
}

} // namespace

// A textured quad of a move's texture from its four corners (top left, top right, bottom left,
// bottom right) and texels.
struct EffectQuad {
  std::array<ScenePrimCorner, 4> corners{};
  std::array<glm::vec2, 4> texels{};
  glm::vec3 tint{1.0F};
  std::int32_t clutRow = 0;
  EffectBlend blend = EffectBlend::Opaque;
};

// A quad or a line on the screen, in the ordering table's entry `order`, added `index`th.
struct OrderedEffect {
  const EffectScreenQuad* quad = nullptr;
  const EffectScreenLine* line = nullptr;
  const SceneEffect* effect = nullptr;
  std::int32_t order = 0;
  std::size_t index = 0;
};

namespace {

// A LINE_F2: one pixel wide, the renderer's white texture in the colour.
ScenePrim linePrim(const EffectScreenLine& line, glm::vec4 centre, rhi::TextureId white) {
  const Mix mix = mixOf(line.blend);
  ScenePrim prim{.shape = ScenePrim::Shape::Line,
                 .color = glm::vec4{flatColorOf(line.color), mix.alpha},
                 .texture = white,
                 .blend = mix.blend};
  prim.corners.at(0) = {
      .clip = centre, .offset = {static_cast<float>(line.from.x), static_cast<float>(line.from.y)}};
  prim.corners.at(1) = {.clip = centre,
                        .offset = {static_cast<float>(line.to.x), static_cast<float>(line.to.y)}};
  return prim;
}

glm::vec2 cornerOffset(const EffectScreenQuad& screen, std::size_t corner) {
  return {static_cast<float>(screen.corners.at(corner).x),
          static_cast<float>(screen.corners.at(corner).y)};
}

// A POLY_F4: the renderer's white texture in the colour, the whole quad mixed by its blend.
ScenePrim flatPrim(const EffectScreenQuad& screen, glm::vec4 centre, rhi::TextureId white) {
  const Mix mix = mixOf(screen.blend);
  ScenePrim prim{.shape = ScenePrim::Shape::Quad,
                 .color = glm::vec4{flatColorOf(screen.color), mix.alpha},
                 .texture = white,
                 .blend = mix.blend};
  for (std::size_t i = 0; i < prim.corners.size(); ++i) {
    prim.corners.at(i) = {.clip = centre, .offset = cornerOffset(screen, i)};
  }
  return prim;
}

// A textured screen quad: its corners from the centre in original pixels, its texels from (u, v).
EffectQuad texturedQuad(const EffectScreenQuad& screen, glm::vec4 centre) {
  EffectQuad quad{.tint = colorOf(screen.color), .clutRow = screen.clutRow, .blend = screen.blend};
  for (std::size_t i = 0; i < quad.corners.size(); ++i) {
    const bool right = (i & 1U) != 0;
    const bool bottom = (i & 2U) != 0;
    quad.corners.at(i) = {.clip = centre, .offset = cornerOffset(screen, i)};
    quad.texels.at(i) = {static_cast<float>(screen.u + (right ? screen.texelWidth : 0)),
                         static_cast<float>(screen.v + (bottom ? screen.texelHeight : 0))};
  }
  return quad;
}

} // namespace

// What the effects drew as the original's own primitives: the ribbons in the world, then the quads
// on the screen, back to front as the ordering table draws them (the far entries first and, within
// an entry, the quad added last first: AddPrim puts it at the head), each at its entry's view
// depth. A quad's opaque texels and its texels with STP are two primitives: the console mixes only
// the second.
void EffectPrims::addEffectPrims(std::vector<ScenePrim>& prims) {
  const render::MapCamera& camera = core_.mapRenderer->camera();
  const glm::mat4 toClip = camera.projection() * camera.view();
  std::vector<OrderedEffect> ordered;
  for (const SceneEffect& effect : techniqueEffectsState_.effects) {
    if (const auto* quad = std::get_if<EffectScreenQuad>(&effect.shape)) {
      ordered.push_back(
          {.quad = quad, .effect = &effect, .order = quad->order, .index = ordered.size()});
    } else if (const auto* line = std::get_if<EffectScreenLine>(&effect.shape)) {
      ordered.push_back(
          {.line = line, .effect = &effect, .order = line->order, .index = ordered.size()});
    } else if (const auto* ribbon = std::get_if<EffectRibbon>(&effect.shape)) {
      addRibbon(prims, effect, *ribbon, toClip);
    }
  }
  std::ranges::sort(ordered, [](const OrderedEffect& a, const OrderedEffect& b) {
    return a.order != b.order ? a.order > b.order : a.index > b.index;
  });
  for (const OrderedEffect& entry : ordered) {
    addScreenEffect(prims, entry, camera);
  }
}

void EffectPrims::addQuad(std::vector<ScenePrim>& prims, const SceneEffect& effect,
                          const EffectQuad& quad) {
  const auto part = [&](TexelPart texels, Mix mix) {
    const std::optional<PrimTexture> texture =
        effectPrimTexture(effect.move, quad.clutRow, texels, effect.palettes);
    if (!texture) {
      return;
    }
    ScenePrim prim{.shape = ScenePrim::Shape::Quad,
                   .corners = quad.corners,
                   .color = glm::vec4{quad.tint, mix.alpha},
                   .texture = texture->id,
                   .blend = mix.blend};
    for (std::size_t i = 0; i < prim.corners.size(); ++i) {
      prim.corners.at(i).uv = quad.texels.at(i) / texture->size;
    }
    prims.push_back(prim);
  };
  if (quad.blend == EffectBlend::Opaque) {
    part(TexelPart::All, {});
  } else {
    part(TexelPart::Solid, {});
    part(TexelPart::SemiTransparent, mixOf(quad.blend));
  }
}

// battle_effect.c: BTL_renderRibbonStrip: a POLY_GT4 between each two pairs of points, its top
// corners in half the colour and its bottom ones in the colour, black at the ribbon's ends.
void EffectPrims::addRibbon(std::vector<ScenePrim>& prims, const SceneEffect& effect,
                            const EffectRibbon& ribbon, const glm::mat4& toClip) {
  const glm::vec4 full{colorOf(ribbon.color), 1.0F};
  const glm::vec4 half{
      colorOf({.x = ribbon.color.x >> 1, .y = ribbon.color.y >> 1, .z = ribbon.color.z >> 1}),
      1.0F};
  const glm::vec4 black{0.0F, 0.0F, 0.0F, 1.0F};
  for (std::size_t i = 1; i < EffectRibbon::Points; ++i) {
    const bool first = i == 1;
    const bool last = i + 1 == EffectRibbon::Points;
    const std::array points{ribbon.top.at(i - 1), ribbon.top.at(i), ribbon.bottom.at(i - 1),
                            ribbon.bottom.at(i)};
    const std::array shades{first ? black : half, last ? black : half, first ? black : full,
                            last ? black : full};
    EffectQuad strip{.texels = RibbonTexels, .clutRow = RibbonClutRow, .blend = EffectBlend::Add};
    for (std::size_t k = 0; k < strip.corners.size(); ++k) {
      strip.corners.at(k) = {.clip = toClip * glm::vec4{effectToWorld(points.at(k)), 1.0F},
                             .shade = shades.at(k)};
    }
    addQuad(prims, effect, strip);
  }
}

void EffectPrims::addScreenEffect(std::vector<ScenePrim>& prims, const OrderedEffect& entry,
                                  const render::MapCamera& camera) {
  const float viewDepth =
      std::max(static_cast<float>(entry.order) * render::OrderingTableStep, render::MapNearClip);
  const glm::vec4 onAxis = camera.projection() * glm::vec4{0.0F, 0.0F, -viewDepth, 1.0F};
  // The screen's centre at that depth: the corners move from it in original pixels.
  const glm::vec4 centre{0.0F, 0.0F, onAxis.z / onAxis.w, 1.0F};
  if (entry.line != nullptr) {
    prims.push_back(linePrim(*entry.line, centre, core_.renderer->whiteTexture()));
  } else if (!entry.quad->textured) {
    prims.push_back(
        flatPrim(techniqueEffectsState_.reduceFlashes ? reducedFlash(*entry.quad) : *entry.quad,
                 centre, core_.renderer->whiteTexture()));
  } else {
    addQuad(prims, *entry.effect, texturedQuad(*entry.quad, centre));
  }
}

game::battle::EffectScreenQuad reducedFlash(game::battle::EffectScreenQuad quad) {
  const std::int32_t width = quad.corners.at(1).x - quad.corners.at(0).x;
  const std::int32_t height = quad.corners.at(2).y - quad.corners.at(0).y;
  if (quad.textured || width < ScreenWidth || height < ScreenHeight) {
    return quad;
  }
  const std::int32_t brightest = std::max({quad.color.x, quad.color.y, quad.color.z});
  if (quad.blend == EffectBlend::Add) {
    quad.blend = EffectBlend::AddQuarter;
  } else if (quad.blend == EffectBlend::Opaque && brightest >= BrightVeil) {
    quad.blend = EffectBlend::AddQuarter;
  }
  return quad;
}

std::optional<PrimTexture>
EffectPrims::effectPrimTexture(const std::string& move, std::int32_t palette, TexelPart part,
                               const game::battle::EffectPalettes& palettes) {
  const game::battle::EffectPaletteRow* rewritten = rewrittenRow(palettes, palette);
  const auto key = std::tuple{move, palette, part,
                              rewritten != nullptr ? std::optional{*rewritten} : std::nullopt};
  if (const auto found = effectPrimTextures_.find(key); found != effectPrimTextures_.end()) {
    return found->second;
  }
  std::optional<PrimTexture> texture;
  auto image =
      effectSheetImage(*core_.files, std::format("effect/{}/texture", move), palette, rewritten);
  if (image) {
    // Colours with STP come at SemiTransparentAlpha, the others opaque, colour 0 clear.
    for (std::size_t alpha = EffectChannels - 1; alpha < image->pixels.size();
         alpha += EffectChannels) {
      std::byte& texel = image->pixels[alpha];
      const bool stp = texel == std::byte{assets::SemiTransparentAlpha};
      const bool solid = texel == Opaque;
      switch (part) {
      case TexelPart::All:
        texel = stp || solid ? Opaque : Clear;
        break;
      case TexelPart::SemiTransparent:
        texel = stp ? Opaque : Clear;
        break;
      case TexelPart::Solid:
        texel = solid ? Opaque : Clear;
        break;
      }
    }
    if (auto made = queueImage(*core_.renderer, *image)) {
      texture = PrimTexture{
          .id = *made,
          .size = {static_cast<float>(image->width), static_cast<float>(image->height)}};
    } else {
      core::logWarning("battle: no screen texture for {}: {}", move, made.error().message);
    }
  } else {
    core::logWarning("battle: no effect texture of {} (palette {}): {}", move, palette,
                     image.error().message);
  }
  effectPrimTextures_.emplace(key, texture);
  return texture;
}

} // namespace dwe::app
