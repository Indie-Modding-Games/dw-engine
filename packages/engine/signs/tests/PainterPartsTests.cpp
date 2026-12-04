#include <dwe/assets/indexed_image.hpp>
#include <dwe/signs/sign_font.hpp>

#include <doctest/doctest.h>

#include <cstddef>
#include <cstdint>
#include <numeric>
#include <string>
#include <vector>

#include "painter/Blur.hpp"
#include "painter/Canvas.hpp"
#include "painter/Grain.hpp"
#include "painter/LineBreaks.hpp"
#include "painter/SignGeometry.hpp"

namespace painter = dwe::signs::painter;
using dwe::assets::IndexedImage;
using dwe::assets::PaletteColor;
using dwe::signs::Coverage;
using dwe::signs::PixelRect;

namespace {

Coverage dot(std::int32_t size) {
  Coverage coverage{.width = size,
                    .height = size,
                    .values = std::vector<float>(static_cast<std::size_t>(size * size))};
  coverage.values[static_cast<std::size_t>(((size / 2) * size) + (size / 2))] = 1.0F;
  return coverage;
}

PaletteColor grey(std::uint8_t level) {
  return {.red = level, .green = level, .blue = level, .alpha = 255};
}

// An 8x8 board of two greys, 100 and 120, in a checker: grain around a mean of 110.
IndexedImage grainyBoard() {
  IndexedImage image{.width = 8, .height = 8, .indices = {}, .palette = {grey(100), grey(120)}};
  for (std::uint32_t index = 0; index < 64; ++index) {
    image.indices.push_back(static_cast<std::uint8_t>(((index % 8) + (index / 8)) % 2));
  }
  return image;
}

// Fills the board's middle 2x2 with the mean grey, as a diffuse clear would, and grains it.
std::vector<float> grainedMiddle(const IndexedImage& image, float tolerance) {
  const PixelRect rect{.x = 0, .y = 0, .width = 8, .height = 8};
  painter::Canvas canvas{image, image.palette, rect};
  const std::vector<bool> area(64, true);
  std::vector<bool> removed(64, false);
  const PixelRect middle{.x = 3, .y = 3, .width = 2, .height = 2};
  painter::forEachPixel(middle, [&](std::int32_t x, std::int32_t y) {
    removed[painter::slotIn(rect, x, y)] = true;
    canvas.set(x, y, {.red = 110.0F, .green = 110.0F, .blue = 110.0F});
  });
  painter::addGrain(canvas, rect, area, removed, tolerance);
  std::vector<float> reds;
  painter::forEachPixel(
      middle, [&](std::int32_t x, std::int32_t y) { reds.push_back(canvas.at(x, y).red); });
  return reds;
}

} // namespace

TEST_CASE("an outline grows the letters a cross step, then a square step") {
  const Coverage cross = painter::dilate(dot(7), 1);
  CHECK(cross.at(3, 2) == 1.0F);
  CHECK(cross.at(2, 3) == 1.0F);
  CHECK(cross.at(2, 2) == 0.0F);
  const Coverage grown = painter::dilate(dot(7), 2);
  CHECK(grown.at(2, 2) == 1.0F);
  CHECK(grown.at(1, 2) == 1.0F);
  CHECK(grown.at(3, 1) == 1.0F);
  CHECK(grown.at(1, 1) == 0.0F);
  CHECK(grown.at(3, 0) == 0.0F);
}

TEST_CASE("a glow's blur spreads the letters evenly and keeps their weight") {
  const Coverage source = dot(21);
  const Coverage soft = painter::blur(source, 1);
  CHECK(std::accumulate(soft.values.begin(), soft.values.end(), 0.0F) == doctest::Approx(1.0F));
  CHECK(soft.at(10, 10) < 1.0F);
  CHECK(soft.at(9, 10) == doctest::Approx(soft.at(11, 10)));
  CHECK(soft.at(10, 9) == doctest::Approx(soft.at(9, 10)));
  CHECK(soft.at(0, 0) == 0.0F);
  CHECK(painter::blur(source, 0).values == source.values);
}

TEST_CASE("coverage is sampled between pixels from the nearest ones") {
  const Coverage edge{.width = 2, .height = 1, .values = {0.0F, 1.0F}};
  CHECK(painter::sample(edge, 0.5F, 0.5F) == doctest::Approx(0.0F));
  CHECK(painter::sample(edge, 1.5F, 0.5F) == doctest::Approx(1.0F));
  CHECK(painter::sample(edge, 1.0F, 0.5F) == doctest::Approx(0.5F));
}

TEST_CASE("a diffuse fill takes the board's grain, unless the board is too unlike its mean") {
  const IndexedImage board = grainyBoard();
  const std::vector<float> grained = grainedMiddle(board, 50.0F);
  for (const float red : grained) {
    const bool grain = red == doctest::Approx(103.0F) || red == doctest::Approx(117.0F);
    CHECK(grain);
  }
  CHECK(grainedMiddle(board, 50.0F) == grained);
  CHECK(grainedMiddle(board, 5.0F) == std::vector<float>(4, 110.0F));
}

TEST_CASE("a sign's text breaks at spaces, after hyphens and at its newlines") {
  const painter::Pieces words = painter::piecesOf("NORTH-WEST GATE");
  CHECK(words.words == std::vector<std::string>{"NORTH-", "WEST", "GATE"});
  CHECK(words.joiners == std::vector<std::string>{"", " "});
  const auto ways = painter::arrangements(words, 2);
  REQUIRE(ways.size() == 3);
  CHECK(ways[0] == std::vector<std::string>{"NORTH-WEST GATE"});
  CHECK(ways[1] == std::vector<std::string>{"NORTH-", "WEST GATE"});
  CHECK(ways[2] == std::vector<std::string>{"NORTH-WEST", "GATE"});

  CHECK(painter::piecesOf("ONE\nTWO").joiners == std::vector<std::string>{" "});
  CHECK(painter::piecesOf("\xE5\x9B\xBD\n\xE5\x9B\xBD").joiners == std::vector<std::string>{""});
  CHECK(painter::arrangements(painter::piecesOf("a b c d e f g h i j k l m n"), 4).empty());
}

TEST_CASE("the box map takes a quad's points to the unit square") {
  const painter::Quad quad{{{.x = 10.0F, .y = 20.0F},
                            {.x = 30.0F, .y = 20.0F},
                            {.x = 30.0F, .y = 40.0F},
                            {.x = 10.0F, .y = 40.0F}}};
  const auto toBox = painter::invert(painter::squareToQuad(quad));
  REQUIRE(toBox);
  const auto centre = painter::mapPoint(*toBox, 20.0, 30.0);
  REQUIRE(centre);
  CHECK(centre->x == doctest::Approx(0.5F));
  CHECK(centre->y == doctest::Approx(0.5F));
  const auto corner = painter::mapPoint(*toBox, 30.0, 40.0);
  REQUIRE(corner);
  CHECK(corner->x == doctest::Approx(1.0F));
  CHECK(corner->y == doctest::Approx(1.0F));
  CHECK(painter::insideQuad(quad, 20.0F, 30.0F));
  CHECK_FALSE(painter::insideQuad(quad, 5.0F, 30.0F));
}
