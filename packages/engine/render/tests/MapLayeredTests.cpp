#include <AssetsImage.hpp>
#include <CoreMath.hpp>

#include <doctest/doctest.h>
#include <map/MapHaze.hpp>
#include <map/MapLayeredCover.hpp>

#include <array>
#include <cstddef>
#include <cstdint>

using dwe::assets::Image;
using dwe::render::coverRects;

namespace {

// A cover of `scale` texels per background pixel over a map of 256 x 128.
struct Cover {
  std::uint32_t scale;
  Image image{.width = 256 * scale, .height = 128 * scale, .pixels = {}};

  explicit Cover(std::uint32_t times) : scale(times) {
    image.pixels.assign(std::size_t{image.width} * image.height * 4, std::byte{0});
  }

  void put(std::uint32_t x, std::uint32_t y) {
    image.pixels[(((std::size_t{y} * image.width) + x) * 4) + 3] = std::byte{255};
  }
};

} // namespace

TEST_CASE("only the squares of a cover that hold something are drawn") {
  Cover cover{2};
  CHECK(coverRects(cover.image, {256.0F, 128.0F}).empty());
  cover.put(70, 10);
  cover.put(140, 20);
  cover.put(300, 200);
  const auto rects = coverRects(cover.image, {256.0F, 128.0F});
  REQUIRE(rects.size() == 2);
  // Two squares side by side are one rectangle.
  CHECK(rects[0].origin == glm::vec2{32.0F, 0.0F});
  CHECK(rects[0].size == glm::vec2{64.0F, 32.0F});
  CHECK(rects[1].origin == glm::vec2{128.0F, 96.0F});
  CHECK(rects[1].size == glm::vec2{32.0F, 32.0F});
}

TEST_CASE("a cover's soft edge is not cut at the side of a square") {
  Cover cover{1};
  cover.put(32, 40);
  const auto rects = coverRects(cover.image, {256.0F, 128.0F});
  REQUIRE(rects.size() == 1);
  // The filter reads that texel from the square on its left too.
  CHECK(rects[0].origin == glm::vec2{0.0F, 32.0F});
  CHECK(rects[0].size == glm::vec2{64.0F, 32.0F});
}

TEST_CASE("a mist that goes by in front is told from birds, gusts and what stays") {
  using dwe::assets::MapPlane;
  const MapPlane mist{.picture = {}, .drift = {10.0F, 0.0F}, .repeat = true};
  const MapPlane birds{.picture = {}, .drift = {58.0F, 0.0F}, .repeat = true};
  const MapPlane leaves{.picture = {}, .breathe = 0.12F};
  CHECK_FALSE(dwe::render::bringsMist({}));
  CHECK_FALSE(dwe::render::bringsMist(std::array{birds, leaves}));
  CHECK(dwe::render::bringsMist(std::array{birds, mist}));
}
