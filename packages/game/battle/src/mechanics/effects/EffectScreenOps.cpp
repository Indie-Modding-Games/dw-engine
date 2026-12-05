#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <optional>
#include <string_view>
#include <vector>

#include "mechanics/effects/EffectOps.hpp"
#include "mechanics/effects/effect_math.hpp"

// What the technique effects draw on the screen as the original's own GPU primitives: the layers,
// sprites and veils (battle_effect.c: BTL_renderScrollingBackground, BTL_renderParallaxSprites,
// BTL_renderScreenSprite, BTL_renderParticleFlashSprite, BTL_renderScreenFade,
// BTL_renderScreenOverlay), and the palettes they rewrite (BTL_addClutLoadPrim,
// BTL_loadClutColors); the arguments come in push order.
namespace dwe::game::battle {

namespace {

namespace fx = effect_math;

using assets::EffectWidth;

constexpr std::int32_t ByteMask = 0xFF;
constexpr std::int32_t Int16Bytes = 2;

// BTL_renderScrollingBackground: 11 x 9 tiles of 32 pixels (0x1f texels), the scroll wrapping at
// 0x140 x 0x100, the first tile 0xc0 left and 0x98 up of the screen's centre.
constexpr std::int32_t TileSize = 32;
constexpr std::int32_t TileTexels = 0x1F;
constexpr std::int32_t TileMask = 0x1F;
constexpr std::int32_t TileShift = 5;
constexpr std::int32_t TileColumns = 11;
constexpr std::int32_t TileRows = 9;
constexpr std::int32_t ScrollWidth = 0x140;
constexpr std::int32_t ScrollHeight = 0x100;
constexpr std::int32_t TilesLeft = 0xC0;
constexpr std::int32_t TilesUp = 0x98;
// BTL_renderParticleFlashSprite, renderParticleFlash: drawn from entry 0x21 (the sprite call lets
// 0xa on, the drawing stops below 0x21) to the back; (x, y) within 0x400 x 0x200 of the centre;
// scale 1024 is 1. Past 0x400 x 0x200 pixels a copy takes more columns, always 3 more than a
// multiple of 4.
constexpr std::int32_t FlashNearest = 0x21;
constexpr std::int32_t FlashMaxX = 0x400;
constexpr std::int32_t FlashMaxY = 0x200;
constexpr std::int32_t FlashScaleShift = 10;
constexpr std::int32_t FlashColumnBits = 3;
// BTL_loadClutColors: a colour's four 16-bit fields, each 5 bits up from the last.
constexpr std::int32_t ClutColorFields = 4;
constexpr std::int32_t ClutFieldShift = 5;
// Both screen layers sort at entry 0x1e of the ordering table, in front of the world.
constexpr std::int32_t ScreenLayerOrder = 0x1E;
// Each frame the original puts a DR_OFFSET back to the screen's centre (DR_OFFSETS: 160, 120) at
// entry 0x20 of the ordering table (battle_main.c, utils.c: AddPrim(org + 0x20, &DR_OFFSETS)), so
// what sorts at that entry or nearer is placed from the screen's centre, and only what sorts
// behind it from the projection's centre (the drawing offset, GsSetOrign).
constexpr std::int32_t ScreenOffsetOrder = 0x20;

// BTL_renderParallaxSprites: a sprite's place is depth * (its point + the offset) >> 7, wrapped
// as the original wraps it (x % 400, then + 360 below 0, then 0xc8 left; y % 320, + 280, 0xa0
// up); its side size * depth >> 8; its texels 0x1f wide from v 0 with the second palette row.
constexpr std::int32_t ParallaxShift = 7;
constexpr std::int32_t ParallaxSizeShift = 8;
constexpr std::int32_t ParallaxWrapX = 400;
constexpr std::int32_t ParallaxWrapY = 320;
constexpr std::int32_t ParallaxBelowX = 360;
constexpr std::int32_t ParallaxBelowY = 280;
constexpr std::int32_t ParallaxLeft = 0xC8;
constexpr std::int32_t ParallaxUp = 0xA0;
constexpr std::int32_t ParallaxClutRow = 1;
// EfeParallaxSprite: s16 size, x, y, depth, u.
constexpr std::int32_t ParallaxSpriteBytes = 10;

constexpr std::int32_t FixedShift = 12;
// BTL_renderScreenSprite: GsSortSprite at an entry of the ordering table (0 to 0xfff), added
// (attribute 0x50000000) in grey 0x80; the turn is in degrees (GsSPRITE rotate / 4096).
constexpr std::int32_t OrderingTableEntries = 0x1000;
constexpr std::int32_t UnsignedShortMask = 0xFFFF;
constexpr std::int32_t DegreesPerTurn = 360;
constexpr std::int32_t AngleUnits = 4096;
// BTL_renderScreenFade: the whole screen at entry 0xffe (behind everything but the background),
// subtracting c / 128 of a texel at VRAM (832, 384) taken as white (255 for 1 as an untextured
// colour).
constexpr std::int32_t FadeOrder = 0xFFE;
constexpr std::int32_t FullColor = 0xFF;
constexpr std::int32_t ColorUnit = 0x80;
// BTL_renderScreenOverlay: mode bit 2 makes it semi-transparent, bits 0 and 1 are the rate.
constexpr std::int32_t OverlaySemiTransparentShift = 2;
constexpr std::int32_t OverlayRateMask = 3;

// The corners of an axis-aligned quad (setXYWH).
std::array<EffectScreenPoint, 4> rectangle(std::int32_t x, std::int32_t y, std::int32_t width,
                                           std::int32_t height) {
  return {EffectScreenPoint{.x = x, .y = y}, EffectScreenPoint{.x = x + width, .y = y},
          EffectScreenPoint{.x = x, .y = y + height},
          EffectScreenPoint{.x = x + width, .y = y + height}};
}

// The extra tiles a side needs to reach a screen edge `half` pixels from the centre, past the
// original's edge at `originalHalf`.
std::int32_t extraTiles(std::int32_t half, std::int32_t originalHalf) {
  return std::max(0, half - originalHalf + TileSize - 1) / TileSize;
}

// A GsSPRITE's 16-bit fields.
std::int32_t int16(std::int32_t value) {
  return static_cast<std::int16_t>(value);
}

// Where a screen primitive at an entry of the ordering table is placed from, in pixels from the
// screen's centre: the screen's centre itself at entry 0x20 or nearer, the projection's centre
// behind it.
EffectScreenPoint originOf(const EffectView& view, std::int32_t order) {
  return order <= ScreenOffsetOrder ? EffectScreenPoint{} : view.centre;
}

// A modulo that stays in [0, divisor).
std::int32_t wrapped(std::int32_t value, std::int32_t divisor) {
  return ((value % divisor) + divisor) % divisor;
}

// Writes `count` colours from the slot's data at `colors` into palette row `row` from colour
// `first` on: as 16-bit colours, or (`fields`) as four 16-bit values each, red, green, blue and STP
// (BTL_loadClutColors: r | g << 5 | b << 10 | stp << 15, each added). A colour past the row's 16
// lands in VRAM beside the palette, which no effect texture reads, so it is dropped.
void loadPalette(EffectSlot& slot, std::int32_t row, std::int32_t first, std::int32_t colors,
                 std::int32_t count, bool fields) {
  EffectPaletteRow& palette = slot.palettes[row];
  for (std::int32_t i = 0; i < count; ++i) {
    std::int32_t color = 0;
    if (fields) {
      const std::int32_t at = colors + (i * ClutColorFields * Int16Bytes);
      for (std::int32_t field = 0; field < ClutColorFields; ++field) {
        color += slot.read(at + (field * Int16Bytes), EffectWidth::Int16)
                 << (field * ClutFieldShift);
      }
    } else {
      color = slot.read(colors + (i * Int16Bytes), EffectWidth::Int16);
    }
    const std::int32_t index = first + i;
    if (index >= 0 && index < static_cast<std::int32_t>(EffectPaletteRow::Colors)) {
      palette.colors.at(static_cast<std::size_t>(index)) =
          static_cast<std::uint16_t>(color & UnsignedShortMask);
    }
  }
}

// battle_effect.c: BTL_renderScrollingBackground: tiles, tile offsets, scroll x and y, brightness.
// Each tile is the texture's 32 x 32 square at the u its tile offset gives, added in the
// brightness's grey; the scroll moves the whole grid, which wraps around its 11 x 9 tiles.
void scrollingBackground(const EffectOp& op, const EffectArgs& args) {
  const EffectView& view = op.engine.camera.view();
  const std::int32_t tiles = args[0];
  const std::int32_t offsets = args[1];
  std::int32_t sx = args[2] % ScrollWidth;
  std::int32_t tx = (sx >> TileShift) % TileColumns;
  if (sx < 0) {
    sx += ScrollWidth;
    tx += TileColumns - 1;
  }
  std::int32_t sy = args[3] % ScrollHeight;
  std::int32_t ty = (sy >> TileShift) % TileRows;
  if (sy < 0) {
    sy += ScrollHeight;
    ty += TileRows - 1;
  }
  const std::int32_t grey = args[4] & ByteMask;
  // At entry 0x1e the tiles are placed from the screen's centre, whatever the drawing offset: they
  // cover the whole 320 x 240 screen with a tile to spare for the scroll. A wider screen than the
  // original's shows more of the same tiles (none extra at 320 x 240).
  const EffectScreenPoint origin = originOf(view, ScreenLayerOrder);
  const std::int32_t extraColumns = extraTiles(view.screen.x / 2, OriginalScreen.x / 2);
  const std::int32_t extraRows = extraTiles(view.screen.y / 2, OriginalScreen.y / 2);
  for (std::int32_t row = -extraRows; row < TileRows + extraRows; ++row) {
    const std::int32_t y = (sy & TileMask) - TilesUp + (row * TileSize) + origin.y;
    const std::int32_t tileRow = wrapped(ty + row, TileRows) * TileColumns;
    for (std::int32_t column = -extraColumns; column < TileColumns + extraColumns; ++column) {
      const std::int32_t x = (sx & TileMask) - TilesLeft + (column * TileSize) + origin.x;
      const std::int32_t tile =
          op.slot.read(tiles + tileRow + wrapped(tx + column, TileColumns), EffectWidth::Int8);
      EffectScreenQuad quad;
      quad.corners = rectangle(x, y, TileSize, TileSize);
      quad.u = op.slot.read(offsets + (tile * Int16Bytes), EffectWidth::Int16);
      quad.texelWidth = TileTexels;
      quad.texelHeight = TileTexels;
      quad.color = {.x = grey, .y = grey, .z = grey};
      quad.blend = EffectBlend::Add;
      quad.order = ScreenLayerOrder;
      op.draw(quad);
    }
  }
}

// battle_effect.c: BTL_renderParallaxSprites: sprites, offset x and y. Each sprite of the list
// (up to a negative size) moves by the offset times its depth, so the deep ones move faster and
// show larger; opaque, with the texture's second palette row.
void parallaxSprites(const EffectOp& op, const EffectArgs& args) {
  const EffectView& view = op.engine.camera.view();
  // At entry 0x1e, placed from the screen's centre, as the scrolling background is.
  const EffectScreenPoint origin = originOf(view, ScreenLayerOrder);
  for (std::int32_t at = args[0];; at += ParallaxSpriteBytes) {
    const std::int32_t size = op.slot.read(at, EffectWidth::Int16);
    if (size < 0 || at + ParallaxSpriteBytes > static_cast<std::int32_t>(op.slot.data.size())) {
      break;
    }
    const std::int32_t px = op.slot.read(at + Int16Bytes, EffectWidth::Int16);
    const std::int32_t py = op.slot.read(at + (2 * Int16Bytes), EffectWidth::Int16);
    const std::int32_t depth = op.slot.read(at + (3 * Int16Bytes), EffectWidth::Int16);
    const std::int32_t u = op.slot.read(at + (4 * Int16Bytes), EffectWidth::Int16);
    // The place is an int16_t before it wraps.
    auto x = static_cast<std::int16_t>((depth * (px + args[1])) >> ParallaxShift);
    auto y = static_cast<std::int16_t>((depth * (py + args[2])) >> ParallaxShift);
    x = static_cast<std::int16_t>(x % ParallaxWrapX);
    y = static_cast<std::int16_t>(y % ParallaxWrapY);
    if (x < 0) {
      x = static_cast<std::int16_t>(x + ParallaxBelowX);
    }
    if (y < 0) {
      y = static_cast<std::int16_t>(y + ParallaxBelowY);
    }
    const auto side = static_cast<std::int16_t>((size * depth) >> ParallaxSizeShift);
    EffectScreenQuad quad;
    quad.corners = rectangle(x - ParallaxLeft + origin.x, y - ParallaxUp + origin.y, side, side);
    quad.u = u;
    quad.texelWidth = TileTexels;
    quad.texelHeight = TileTexels;
    quad.clutRow = ParallaxClutRow;
    quad.order = ScreenLayerOrder;
    op.draw(quad);
  }
}

// battle_effect.c: BTL_renderScreenSprite: x, y, u, v, width, height, pivot x and y, turn, entry,
// scale x and y (4096 is 1), palette row. The sprite's pivot texel lands on (x, y) from the
// projection's centre (from the screen's centre at entry 0x20 or nearer), the sprite scaled and
// turned clockwise round it; a negative palette row (its negation is the row) moves it back by the
// drawing offset, which behind entry 0x20 places it from the screen's centre.
void screenSprite(const EffectOp& op, const EffectArgs& args) {
  const EffectView& view = op.engine.camera.view();
  const std::int32_t order = args[9];
  if (order < 0 || order >= OrderingTableEntries) {
    return;
  }
  const std::int32_t row = args[12];
  // From the origin of its entry; a negative palette row moves it back by the drawing offset
  // (0xa0 - ox, 0x78 - oy), which puts it on the screen's centre when it sorts behind entry 0x20.
  const EffectScreenPoint origin = originOf(view, order);
  EffectScreenPoint at{.x = int16(args[0]) + origin.x, .y = int16(args[1]) + origin.y};
  if (row < 0) {
    at.x -= view.centre.x;
    at.y -= view.centre.y;
  }
  const std::int32_t width = args[4] & UnsignedShortMask;
  const std::int32_t height = args[5] & UnsignedShortMask;
  const std::int32_t pivotX = int16(args[6]);
  const std::int32_t pivotY = int16(args[7]);
  const std::int32_t angle = args[8] * AngleUnits / DegreesPerTurn;
  const std::int32_t cosine = fx::rcos(angle);
  const std::int32_t sine = fx::rsin(angle);
  const std::int32_t scaleX = int16(args[10]);
  const std::int32_t scaleY = int16(args[11]);
  EffectScreenQuad quad;
  for (std::size_t i = 0; i < quad.corners.size(); ++i) {
    const std::int32_t x = ((((i & 1U) != 0 ? width : 0) - pivotX) * scaleX) >> FixedShift;
    const std::int32_t y = ((((i & 2U) != 0 ? height : 0) - pivotY) * scaleY) >> FixedShift;
    quad.corners.at(i) = {.x = at.x + (((x * cosine) - (y * sine)) >> FixedShift),
                          .y = at.y + (((x * sine) + (y * cosine)) >> FixedShift)};
  }
  quad.u = args[2];
  quad.v = args[3];
  quad.texelWidth = width;
  quad.texelHeight = height;
  quad.clutRow = std::abs(row);
  quad.blend = EffectBlend::Add;
  quad.order = order;
  op.draw(quad);
}

// battle_effect.c: BTL_renderScreenFade (brightness) and BTL_renderScreenOverlay (entry, colour,
// mode): a veil over the screen. The fade is placed from the screen's corner, whatever the drawing
// offset, and subtracts its grey; the overlay is placed from its entry's origin (the screen's
// centre at entry 0x20 or nearer, as Aurora Freeze's 10), in its colour, mixed by its mode. Both
// cover the original's 320 x 240 and, on a wider screen, as much more of it.
void screenVeil(const EffectOp& op, const EffectArgs& args, bool fade) {
  const EffectView& view = op.engine.camera.view();
  const EffectScreenPoint extra{.x = std::max(0, view.screen.x - OriginalScreen.x) / 2,
                                .y = std::max(0, view.screen.y - OriginalScreen.y) / 2};
  EffectScreenPoint corner{.x = -(OriginalScreen.x / 2) - extra.x,
                           .y = -(OriginalScreen.y / 2) - extra.y};
  EffectScreenQuad quad;
  quad.textured = false;
  if (fade) {
    const std::int32_t grey = std::min(FullColor, (args[0] & ByteMask) * FullColor / ColorUnit);
    quad.color = {.x = grey, .y = grey, .z = grey};
    quad.blend = EffectBlend::Subtract;
    quad.order = FadeOrder;
  } else {
    const EffectVector color = op.slot.vectorAt(args[1]);
    quad.color = {.x = color.x & ByteMask, .y = color.y & ByteMask, .z = color.z & ByteMask};
    const std::int32_t mode = args[2];
    quad.blend = (mode >> OverlaySemiTransparentShift) != 0
                     ? static_cast<EffectBlend>(mode & OverlayRateMask)
                     : EffectBlend::Opaque;
    quad.order = args[0];
    const EffectScreenPoint origin = originOf(view, quad.order);
    corner.x += origin.x;
    corner.y += origin.y;
  }
  quad.corners = rectangle(corner.x, corner.y, OriginalScreen.x + (2 * extra.x),
                           OriginalScreen.y + (2 * extra.y));
  op.draw(quad);
}

// The cells of a particle flash's copies (efe.c: renderParticleFlash): the point they meet on,
// their half sides, the last column and row, a cell's size in pixels and texels, and the screen's
// edges from the projection's centre.
struct FlashCells {
  EffectScreenPoint point;
  EffectScreenPoint half;
  std::int32_t cols = 0;
  std::int32_t rows = 0;
  EffectScreenPoint cell;
  EffectScreenPoint texels;
  EffectScreenPoint min;
  EffectScreenPoint max;
};

std::optional<FlashCells> flashCells(const EffectView& view, const EffectArgs& args) {
  const std::int32_t scale = int16(args[6]);
  const std::int32_t w1 = args[4] - 1;
  const std::int32_t h1 = args[5] - 1;
  std::int32_t sx = (scale * w1) >> FlashScaleShift;
  std::int32_t sy = (scale * h1) >> FlashScaleShift;
  if (sx <= 0 || sy <= 0) {
    return std::nullopt;
  }
  ++sx;
  ++sy;
  std::int32_t cols = 0;
  if (sx >= FlashMaxX || sy >= FlashMaxY) {
    cols = (((sx + 1) / FlashMaxX) + 1) | FlashColumnBits;
  }
  const std::int32_t rows = ((sy + 1) / FlashMaxY) + 1;
  const std::int32_t left = -(std::max(view.screen.x, OriginalScreen.x) / 2) - view.centre.x;
  const std::int32_t top = -(std::max(view.screen.y, OriginalScreen.y) / 2) - view.centre.y;
  return FlashCells{.point = {.x = args[0], .y = args[1]},
                    .half = {.x = sx, .y = sy},
                    .cols = cols,
                    .rows = rows,
                    .cell = {.x = (sx + 1) / (cols + 1), .y = (sy + 1) / (rows + 1)},
                    .texels = {.x = (w1 + 1) / (cols + 1), .y = (h1 + 1) / (rows + 1)},
                    .min = {.x = left, .y = top},
                    .max = {.x = left + std::max(view.screen.x, OriginalScreen.x),
                            .y = top + std::max(view.screen.y, OriginalScreen.y)}};
}

// Whether the span from `from` one step on misses the screen between `low` and `high`.
bool offScreen(std::int32_t from, std::int32_t step, std::int32_t low, std::int32_t high) {
  return std::max(from, from + step) < low || std::min(from, from + step) > high;
}

// One copy of the flash, mirrored to the right or below, cell by cell; the last cell ends on the
// point.
void flashCopy(const EffectOp& op, const EffectArgs& args, const FlashCells& cells, bool mirrorX,
               bool mirrorY) {
  const EffectScreenPoint centre = op.engine.camera.view().centre;
  const std::int32_t stepX = mirrorX ? -cells.cell.x : cells.cell.x;
  const std::int32_t stepY = mirrorY ? -cells.cell.y : cells.cell.y;
  const EffectScreenPoint& at = cells.point;
  for (std::int32_t j = 0; j <= cells.rows; ++j) {
    const std::int32_t py = (mirrorY ? at.y + cells.half.y : at.y - cells.half.y) + (stepY * j);
    if (offScreen(py, stepY, cells.min.y, cells.max.y)) {
      continue;
    }
    const std::int32_t farY = j == cells.rows ? at.y : py + stepY;
    for (std::int32_t i = 0; i <= cells.cols; ++i) {
      const std::int32_t px = (mirrorX ? at.x + cells.half.x : at.x - cells.half.x) + (stepX * i);
      if (offScreen(px, stepX, cells.min.x, cells.max.x)) {
        continue;
      }
      const std::int32_t farX = i == cells.cols ? at.x : px + stepX;
      EffectScreenQuad quad;
      quad.corners = rectangle(px + centre.x, py + centre.y, farX - px, farY - py);
      quad.u = args[2] + (cells.texels.x * i);
      quad.v = args[3] + (cells.texels.y * j);
      quad.texelWidth = cells.texels.x - 1;
      quad.texelHeight = cells.texels.y - 1;
      quad.clutRow = args[8];
      quad.blend = EffectBlend::Add;
      quad.order = args[7];
      op.draw(quad);
    }
  }
}

// battle_effect.c: BTL_renderParticleFlashSprite (x, y, u, v, width, height, scale, entry, palette
// row) and efe.c: renderParticleFlash: the texels drawn four times round (x, y) from the
// projection's centre, mirrored to the right and below, each copy (scale * (side - 1) >> 10) + 1
// pixels a side, added. Each copy is cut in cells as the original cuts it (two rows; more columns
// and rows only past 0x400 x 0x200 pixels), the last cell ending on (x, y); a cell off the screen
// is not drawn.
void particleFlash(const EffectOp& op, const EffectArgs& args) {
  const std::int32_t order = args[7];
  if (order < FlashNearest || order >= OrderingTableEntries) {
    return;
  }
  if (std::abs(args[0]) >= FlashMaxX || std::abs(args[1]) >= FlashMaxY) {
    return;
  }
  const std::optional<FlashCells> cells = flashCells(op.engine.camera.view(), args);
  if (!cells) {
    return;
  }
  flashCopy(op, args, *cells, false, false);
  flashCopy(op, args, *cells, true, false);
  flashCopy(op, args, *cells, false, true);
  flashCopy(op, args, *cells, true, true);
}

constexpr auto ScreenOps = std::to_array<EffectOpEntry>({
    {.name = "render_scrolling_background", .run = scrollingBackground, .minArgs = 5},
    {.name = "render_parallax_sprites", .run = parallaxSprites, .minArgs = 3},
    {.name = "render_screen_sprite", .run = screenSprite, .minArgs = 13},
    {.name = "render_screen_fade",
     .run = [](const EffectOp& op, const EffectArgs& args) { screenVeil(op, args, true); },
     .minArgs = 1},
    {.name = "render_screen_overlay",
     .run = [](const EffectOp& op, const EffectArgs& args) { screenVeil(op, args, false); },
     .minArgs = 3},
    {.name = "render_particle_flash", .run = particleFlash, .minArgs = 9},
    // battle_effect.c: BTL_addClutLoadPrim: depth, palette row, colours, index: the 16 colours from
    // the index on into the row, by a DR_LOAD at the depth's entry of the ordering table. The
    // console loads them as it draws that entry, so the primitives behind it take them from the
    // next frame on; here every primitive of the frame does.
    {.name = "queue_clut_load",
     .run =
         [](const EffectOp& op, const EffectArgs& args) {
           loadPalette(op.slot, args[1], 0, args[2] + (args[3] * Int16Bytes),
                       static_cast<std::int32_t>(EffectPaletteRow::Colors), false);
         },
     .minArgs = 4},
    // battle_effect.c: BTL_loadClutColors: palette row, first colour, count, colours (LoadImage, at
    // once); a count past 16 or below 1 loads nothing.
    {.name = "load_clut_colors",
     .run =
         [](const EffectOp& op, const EffectArgs& args) {
           if (args[2] > 0 && args[2] <= static_cast<std::int32_t>(EffectPaletteRow::Colors)) {
             loadPalette(op.slot, args[0], args[1], args[3], args[2], true);
           }
         },
     .minArgs = 4},
});

} // namespace

bool screenOp(const EffectOp& op, std::string_view name, const EffectArgs& args) {
  return runEffectOp(ScreenOps, op, name, args);
}

} // namespace dwe::game::battle
