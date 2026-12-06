#pragma once

#include <EffectGeometry.hpp>

#include <array>
#include <compare>
#include <cstddef>
#include <cstdint>
#include <map>
#include <optional>
#include <variant>

namespace dwe::game::battle {

// How a sprite mixes with what is behind it (GsSPRITE attribute bits 28 to 30): one of the four
// semi-transparency rates, or opaque.
enum class EffectBlend : std::uint8_t { Average, Add, Subtract, AddQuarter, Opaque };

// A sprite at a world point, facing the screen (battle_effect.c: BTL_renderProjectedSprite and
// BTL_renderCenteredSprite: GsSortSprite at the point's projection). Its size on screen is the
// texels' times scale / 4096 at the original's projection, which in the world is
// texels * scale / 32 units (scale * VIEWPORT_DISTANCE << 5 over the depth / 4).
struct EffectSprite {
  EffectVector position;
  // The texel colours times color / 128.
  EffectVector color{128, 128, 128};
  std::int32_t scaleX = 4096;
  std::int32_t scaleY = 4096;
  // The texels of the slot's texture, from its top left corner.
  std::int32_t u = 0;
  std::int32_t v = 0;
  std::int32_t width = 0;
  std::int32_t height = 0;
  // The texel drawn on the point, which the sprite turns and scales around.
  std::int32_t pivotX = 0;
  std::int32_t pivotY = 0;
  // A clockwise turn on screen around the pivot, in degrees (GsSPRITE rotate / 4096).
  std::int32_t rotate = 0;
  EffectBlend blend = EffectBlend::Opaque;
  // The palette row of the slot's texture, from its first.
  std::int32_t clutRow = 0;

  bool operator==(const EffectSprite&) const = default;
};

// An object of the slot's model drawn with a world transform (battle_effect.c: BTL_drawTMD,
// BTL_drawTMDYXZ: the instance's position, its rotation and a scale), with the colour the scripts
// gave its primitives (BTL_setEFEModelObjectColor; 128 is 1) and the texels its UV animation moved
// them by (BTL_offsetEFEPrimitiveUVs).
struct EffectModel {
  std::int32_t object = 0;
  EffectMatrix transform;
  std::optional<EffectVector> color;
  std::int32_t uOffset = 0;
  std::int32_t vOffset = 0;

  bool operator==(const EffectModel&) const = default;
};

// A particle of a technique's emitter (battle_effect.c: BTL_renderParticleEmitters): a line from
// `from` to `to` in the emitter's colour (drawLine2P, opaque, 255 is full), or, for a glowing
// kind (0 and 2) whose `from` is nearer the camera than StreakGlowDepth, the common glow there
// (effect_common.c: renderFXParticle: StreakGlowSize units wide, added, tinted by the colour,
// 128 is 1).
struct EffectStreak {
  EffectVector from;
  EffectVector to;
  EffectVector color;
  bool glows = false;

  bool operator==(const EffectStreak&) const = default;
};

// The view depth from which a glowing streak is a line instead (depth >> 2 < 1000), and the glow's
// world size (renderFXParticle's 0x19).
inline constexpr std::int32_t StreakGlowDepth = 4000;
inline constexpr std::int32_t StreakGlowSize = 25;

// A puff of a technique's cloud (efe.c: createCloudFX, tickCloudFX, renderCloudFX): a 32 x 32
// frame of the common effect sheet (DEFEFF, its first row of frames and palette) at `u`, added,
// grey `shade` (128 is 1) and `scale` times 32 units wide (4096 is 1), facing the screen.
struct EffectCloud {
  EffectVector position;
  std::int32_t u = 0;
  std::int32_t shade = 128;
  std::int32_t scale = 4096;

  bool operator==(const EffectCloud&) const = default;
};

// A flash of a technique (efe.c: EFECreateFlash, tickEFEFlash, renderEFEFlash): the glow of the
// light sheet (SPOT256's 64 x 64 quarter at `u`, v 64, drawn four times mirrored around its
// corner) centred on `position`, tinted by `color` (128 is 1) and mixed by `blend`. Its half side
// in the original's pixels is (scale * 63 >> 10) + 1, with scale = focal * size * 10 / depth + bump
// (nothing drawn from 0x8000 on), and it sorts at `fixedDepth` * 16 of view depth when that is
// positive, at its own depth otherwise.
struct EffectFlash {
  EffectVector position;
  EffectVector color;
  std::int32_t size = 0;
  std::int32_t bump = 0;
  std::int32_t u = 0;
  EffectBlend blend = EffectBlend::Add;
  std::int32_t fixedDepth = 0;

  bool operator==(const EffectFlash&) const = default;
};

// A quad a technique draws on the screen instead of in the world (battle_effect.c:
// BTL_renderScrollingBackground, BTL_renderParallaxSprites: a POLY_FT4 at screen coordinates;
// BTL_renderScreenSprite: a GsSPRITE; BTL_renderScreenFade, BTL_renderScreenOverlay: a whole-screen
// veil).
// Corners 0, 1, 2 and 3 are the top left, top right, bottom left and bottom right; their texels
// run from (u, v) over texelWidth x texelHeight of the slot's texture with palette row clutRow,
// times color / 128, mixed by blend (a texel without STP is drawn opaque, as the console does). It
// sorts at entry `order` of the original's ordering table: 0 in front, 0xFFF at the back, 16 units
// of view depth each.
struct EffectScreenQuad {
  std::array<EffectScreenPoint, 4> corners{};
  std::int32_t u = 0;
  std::int32_t v = 0;
  std::int32_t texelWidth = 0;
  std::int32_t texelHeight = 0;
  EffectVector color{128, 128, 128};
  std::int32_t clutRow = 0;
  EffectBlend blend = EffectBlend::Opaque;
  std::int32_t order = 0;
  // An untextured quad (POLY_F4) is all its colour, 255 for 1, and has no texels.
  bool textured = true;

  bool operator==(const EffectScreenQuad&) const = default;
};

// A one-pixel line a technique draws on the screen (battle_effect.c: BTL_renderEFELine,
// BTL_renderParallelLines, BTL_renderWireframeBox: LINE_F2 and LINE_F4), from `from` to `to` in
// pixels from the screen's centre, in its colour (255 is 1), mixed by blend, at entry `order` of
// the ordering table.
struct EffectScreenLine {
  EffectScreenPoint from;
  EffectScreenPoint to;
  EffectVector color{255, 255, 255};
  EffectBlend blend = EffectBlend::Opaque;
  std::int32_t order = 0;

  bool operator==(const EffectScreenLine&) const = default;
};

// A ribbon of light (battle_effect.c: BTL_renderRibbonStrip): nine quads between ten pairs of
// world points, each quad the texture's 32 x 32 texels at (104, 0) with palette row 2, added, its
// top edge in half the colour and its bottom edge in the colour (shaded, 128 is 1); the ends of
// the ribbon are black.
struct EffectRibbon {
  static constexpr std::size_t Points = 10;
  std::array<EffectVector, Points> top{};
  std::array<EffectVector, Points> bottom{};
  EffectVector color;

  bool operator==(const EffectRibbon&) const = default;
};

// A palette row of an effect's texture as its scripts rewrote it in the console's CLUT
// (battle_effect.c: BTL_addClutLoadPrim, BTL_loadClutColors): the colours they wrote, in the
// original's 16-bit form; the others stay the texture's. The change lasts until the effect is
// loaded again.
struct EffectPaletteRow {
  static constexpr std::size_t Colors = 16;
  std::array<std::optional<std::uint16_t>, Colors> colors{};

  auto operator<=>(const EffectPaletteRow&) const = default;
};
// A slot's rewritten palette rows, by row of the effect's CLUT.
using EffectPalettes = std::map<std::int32_t, EffectPaletteRow>;

using EffectShape = std::variant<EffectSprite, EffectModel, EffectStreak, EffectCloud, EffectFlash,
                                 EffectScreenQuad, EffectRibbon, EffectScreenLine>;

// One thing a slot's render scripts drew this frame.
struct EffectDraw {
  std::size_t slot = 0;
  EffectShape shape;

  bool operator==(const EffectDraw&) const = default;
};

} // namespace dwe::game::battle
