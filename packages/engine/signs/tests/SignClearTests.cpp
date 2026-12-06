#include <SignsSignPainter.hpp>

#include <doctest/doctest.h>

#include <cstdint>
#include <vector>

#include "SignPainterFixture.hpp"

using namespace dwe::signs;
using namespace dwe::signs::testing;

TEST_CASE("inpainting clears a sign's letters with the shading around them") {
  const std::vector<PaletteColor> palette = testPalette();
  // A board that goes from black on the left to white on the right, with red letters on it.
  IndexedImage image = filled(20, 10, 0);
  for (std::int32_t y = 0; y < 10; ++y) {
    for (std::int32_t x = 10; x < 20; ++x) {
      image.indices[(static_cast<std::size_t>(y) * 20) + static_cast<std::size_t>(x)] = 1;
    }
  }
  for (std::int32_t x = 4; x < 16; ++x) {
    image.indices[(std::size_t{5} * 20) + static_cast<std::size_t>(x)] = 2;
  }
  Sign sign = textSign({.x = 3, .y = 3, .width = 14, .height = 4});
  sign.clear.mode = SignClear::Mode::Inpaint;

  const PixelRect changed = paintSign(image, palette, sign, "", boldFont());

  CHECK(changed == PixelRect{.x = 3, .y = 3, .width = 14, .height = 4});
  CHECK(countOf(image, 2) == 0);
  // Nothing outside the rectangle changes.
  CHECK(pixel(image, 2, 5) == 0);
  CHECK(pixel(image, 17, 5) == 1);
  // Across the board the cleared pixels go from dark to light, as the board around them does.
  const auto brightness = [&](std::int32_t x) { return palette[pixel(image, x, 5)].red; };
  CHECK(brightness(6) < brightness(9));
  CHECK(brightness(9) <= brightness(13));
  CHECK(brightness(6) > 0);
  CHECK(brightness(3) < 40);
  CHECK(brightness(16) > 200);
}

TEST_CASE("a fill clears with the colour around the rectangle or the one given") {
  const std::vector<PaletteColor> palette = testPalette();
  IndexedImage image = filled(12, 8, 3);
  for (std::int32_t x = 3; x < 9; ++x) {
    image.indices[(std::size_t{4} * 12) + static_cast<std::size_t>(x)] = 2;
  }
  Sign sign = textSign({.x = 2, .y = 2, .width = 8, .height = 4});
  sign.clear.mode = SignClear::Mode::Fill;
  IndexedImage sampled = image;
  paintSign(sampled, palette, sign, "", boldFont());
  CHECK(countOf(sampled, 2) == 0);
  CHECK(countOf(sampled, 3) == 12 * 8);

  sign.clear.color = PaletteColor{.red = 250, .green = 250, .blue = 250, .alpha = 255};
  IndexedImage given = image;
  paintSign(given, palette, sign, "", boldFont());
  CHECK(countOf(given, 1) == 8 * 4);
}

TEST_CASE("a diffuse clear removes only what differs from the board, inside its quad") {
  const std::vector<PaletteColor> palette = testPalette();
  // A dark grey board (index 6) with a green frame (3) around it and white letters (1) on it.
  IndexedImage image = filled(24, 16, 3);
  for (std::int32_t y = 2; y < 14; ++y) {
    for (std::int32_t x = 2; x < 22; ++x) {
      image.indices[(static_cast<std::size_t>(y) * 24) + static_cast<std::size_t>(x)] = 6;
    }
  }
  for (std::int32_t x = 6; x < 18; ++x) {
    image.indices[(std::size_t{7} * 24) + static_cast<std::size_t>(x)] = 1;
    image.indices[(std::size_t{8} * 24) + static_cast<std::size_t>(x)] = 1;
  }
  Sign sign = textSign({.x = 0, .y = 0, .width = 24, .height = 16});
  sign.clear.mode = SignClear::Mode::Diffuse;
  // The quad keeps clear of the frame's left and right sides.
  sign.clear.quad =
      std::array<PixelPoint, 4>{PixelPoint{.x = 2, .y = 0}, PixelPoint{.x = 22, .y = 0},
                                PixelPoint{.x = 22, .y = 16}, PixelPoint{.x = 2, .y = 16}};
  sign.clear.grow = 0;

  paintSign(image, palette, sign, "", boldFont());

  CHECK(countOf(image, 1) == 0);
  // The letters became board; the frame's sides, outside the quad, stay.
  CHECK(pixel(image, 10, 7) == 6);
  CHECK(pixel(image, 0, 7) == 3);
  CHECK(pixel(image, 23, 7) == 3);
}

TEST_CASE("a transparent clear lets the sprite's backdrop show and draws hard-edged letters") {
  const std::vector<PaletteColor> palette = testPalette();
  // A lit sprite: old red lettering on a see-through page.
  IndexedImage image = filled(64, 32, 20);
  for (std::int32_t x = 10; x < 54; ++x) {
    image.indices[(std::size_t{16} * 64) + static_cast<std::size_t>(x)] = 2;
  }
  Sign sign = textSign({.x = 8, .y = 4, .width = 48, .height = 24});
  sign.clear.mode = SignClear::Mode::Transparent;
  sign.style.colors = SignColors::All;

  IndexedImage cleared = image;
  paintSign(cleared, palette, sign, "", boldFont());
  CHECK(countOf(cleared, 2) == 0);
  CHECK(countOf(cleared, 20) == 64 * 32);

  IndexedImage written = image;
  paintSign(written, palette, sign, "LIT", boldFont());
  CHECK(countOf(written, 2) == 0);
  // Letters in the sign's colour with no greys blended at their edges; the rest stays see-through.
  CHECK(countOf(written, 1) > 20);
  CHECK(countOf(written, 1) + countOf(written, 20) == 64 * 32);
}
