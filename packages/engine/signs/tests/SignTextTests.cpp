#include <SignFont.hpp>
#include <SignsSignPainter.hpp>

#include <doctest/doctest.h>

#include <algorithm>
#include <cstdint>
#include <vector>

#include "SignPainterFixture.hpp"

using namespace dwe::signs;
using namespace dwe::signs::testing;

TEST_CASE("a sign's text is drawn in its region with palette colours only") {
  const std::vector<PaletteColor> palette = testPalette();
  IndexedImage image = filled(64, 32, 0);
  const PixelRect region{.x = 8, .y = 4, .width = 48, .height = 24};
  const Sign sign = textSign(region);

  const PixelRect changed = paintSign(image, palette, sign, "OPEN", boldFont());

  REQUIRE(changed.width > 0);
  CHECK(changed.x >= region.x);
  CHECK(changed.y >= region.y);
  CHECK(changed.x + changed.width <= region.x + region.width);
  CHECK(changed.y + changed.height <= region.y + region.height);
  // Solid strokes in white, antialiased edges in greys of the palette, never the transparent one.
  CHECK(countOf(image, 1) > 20);
  CHECK(countOf(image, 20) == 0);
  CHECK(countOf(image, 2) == 0);
  // Centred: the ink's middle is near the region's.
  const PixelRect ink = inkOf(image, 1);
  CHECK(std::abs((ink.x + (ink.width / 2)) - 32) <= 2);
  CHECK(std::abs((ink.y + (ink.height / 2)) - 16) <= 2);
}

TEST_CASE("a long text shrinks to fit its region unless fit is off") {
  const std::vector<PaletteColor> palette = testPalette();
  const PixelRect region{.x = 4, .y = 4, .width = 40, .height = 16};
  Sign sign = textSign(region);
  sign.size = 14.0F;
  sign.clear.mode = SignClear::Mode::None;
  IndexedImage fitted = filled(80, 24, 0);
  paintSign(fitted, palette, sign, "RECYCLING", boldFont());
  const PixelRect fittedInk = paintedOf(fitted, 0);
  CHECK(fittedInk.x >= region.x);
  CHECK(fittedInk.x + fittedInk.width <= region.x + region.width);
  CHECK(fittedInk.width >= 30);

  sign.fit = false;
  IndexedImage cut = filled(80, 24, 0);
  paintSign(cut, palette, sign, "RECYCLING", boldFont());
  // The text runs past both ends of the region, which clips it.
  const PixelRect cutInk = inkOf(cut, 1);
  CHECK(cutInk.x == region.x);
  CHECK(cutInk.x + cutInk.width == region.x + region.width);
}

TEST_CASE("rotation, vertical text and corners turn the text") {
  const std::vector<PaletteColor> palette = testPalette();
  const PixelRect region{.x = 0, .y = 0, .width = 48, .height = 48};
  Sign flat = textSign(region);
  flat.size = 10.0F;
  IndexedImage across = filled(48, 48, 0);
  paintSign(across, palette, flat, "SALE", boldFont());
  const PixelRect acrossInk = paintedOf(across, 0);
  CHECK(acrossInk.width > acrossInk.height);

  Sign turned = flat;
  turned.rotation = 90.0F;
  IndexedImage rotated = filled(48, 48, 0);
  paintSign(rotated, palette, turned, "SALE", boldFont());
  const PixelRect rotatedInk = paintedOf(rotated, 0);
  CHECK(rotatedInk.height > rotatedInk.width);

  Sign stacked = flat;
  stacked.vertical = true;
  IndexedImage vertical = filled(48, 48, 0);
  paintSign(vertical, palette, stacked, "SALE", boldFont());
  const PixelRect verticalInk = paintedOf(vertical, 0);
  CHECK(verticalInk.height > verticalInk.width * 2);

  // Corners that mirror the box draw the text mirrored: its ink moves to the other side.
  Sign quad = flat;
  quad.align = HorizontalAlign::Left;
  quad.fit = false;
  quad.size = 8.0F;
  IndexedImage left = filled(48, 48, 0);
  paintSign(left, palette, quad, "AB", boldFont());
  quad.corners =
      std::array<PixelPoint, 4>{PixelPoint{.x = 48, .y = 0}, PixelPoint{.x = 0, .y = 0},
                                PixelPoint{.x = 0, .y = 48}, PixelPoint{.x = 48, .y = 48}};
  IndexedImage mirrored = filled(48, 48, 0);
  paintSign(mirrored, palette, quad, "AB", boldFont());
  CHECK(inkOf(left, 1).x < 12);
  CHECK(inkOf(mirrored, 1).x + inkOf(mirrored, 1).width > 36);
}

TEST_CASE("an outline and a glow surround the letters, region colours keep to the original's") {
  const std::vector<PaletteColor> palette = testPalette();
  const PixelRect region{.x = 0, .y = 0, .width = 48, .height = 24};
  Sign neon = textSign(region);
  neon.size = 12.0F;
  neon.style.color = {.red = 255, .green = 255, .blue = 255, .alpha = 255};
  neon.style.outline =
      SignOutline{.color = {.red = 255, .green = 0, .blue = 0, .alpha = 255}, .width = 1};
  neon.style.glow = SignGlow{
      .color = {.red = 0, .green = 255, .blue = 0, .alpha = 255}, .radius = 2, .strength = 1};
  IndexedImage image = filled(48, 24, 0);
  paintSign(image, palette, neon, "A", boldFont());
  CHECK(countOf(image, 1) > 0);
  CHECK(countOf(image, 2) > 0);
  CHECK(countOf(image, 3) > 0);

  // With region colours, only black (all the region has) and the white of one pixel may appear.
  IndexedImage limited = filled(48, 24, 0);
  limited.indices[0] = 1;
  neon.style.colors = SignColors::Region;
  paintSign(limited, palette, neon, "A", boldFont());
  CHECK(std::ranges::all_of(limited.indices, [](std::uint8_t index) { return index <= 1; }));
}

TEST_CASE("a sign font draws the letters it lacks with its fallbacks, on the same baseline") {
  auto latin = SignFont::load(fontFile("noto_sans_bold"));
  REQUIRE_MESSAGE(latin.has_value(), latin.error().message);
  constexpr float Size = 20.0F;
  CHECK(latin->drawLine("东京", Size, 0.0F).advance == doctest::Approx(0.0F));
  auto chinese = SignFont::load(fontFile("cjk/noto_sans_cjk_sc"));
  REQUIRE_MESSAGE(chinese.has_value(), chinese.error().message);
  latin->addFallback(std::move(*chinese));
  const TextLine both = latin->drawLine("A东京", Size, 0.0F);
  const TextLine letter = latin->drawLine("A", Size, 0.0F);
  CHECK(both.advance == doctest::Approx(letter.advance + (2.0F * Size)).epsilon(0.05));
  CHECK(both.ink.width > letter.ink.width);
  CHECK(latin->drawLine("A", Size, 0.0F).advance == doctest::Approx(letter.advance));
}
