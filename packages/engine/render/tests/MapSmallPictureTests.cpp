#include <RenderMapScene.hpp>

#include <doctest/doctest.h>

#include <cstddef>
#include <cstdint>
#include <vector>

#include "map/MapSmallPicture.hpp"

using dwe::render::MapSceneData;
using dwe::render::smallPictureOf;

namespace {

int channel(const dwe::assets::Image& picture, std::size_t pixel, std::size_t at) {
  return std::to_integer<int>(picture.pixels.at((pixel * 4) + at));
}

// A map of 4 x 2 pixels: the left half black and white in turns, the right one red.
MapSceneData smallMap() {
  MapSceneData scene;
  scene.camera.backgroundSize = {4.0F, 2.0F};
  scene.images.background = {
      .width = 4, .height = 2, .indices = {0, 1, 2, 2, 1, 0, 2, 2}, .palette = {}};
  scene.images.backgroundPalettes = {{{.red = 0, .green = 0, .blue = 0},
                                      {.red = 200, .green = 200, .blue = 200},
                                      {.red = 255, .green = 0, .blue = 0}}};
  return scene;
}

} // namespace

TEST_CASE("the small picture is half the map, opaque, with the colours of its day") {
  const dwe::assets::Image small = smallPictureOf(smallMap());
  REQUIRE(small.width == 2);
  REQUIRE(small.height == 1);
  REQUIRE(small.pixels.size() == 8);
  CHECK(channel(small, 0, 0) == 100);
  CHECK(channel(small, 0, 3) == 255);
  CHECK(channel(small, 1, 0) == 255);
  CHECK(channel(small, 1, 1) == 0);
}

TEST_CASE("the small picture is of the art drawn, however fine it is") {
  MapSceneData scene = smallMap();
  dwe::assets::Image fine{.width = 16, .height = 8, .pixels = {}};
  for (int pixel = 0; pixel < 16 * 8; ++pixel) {
    fine.pixels.insert(fine.pixels.end(),
                       {std::byte{10}, std::byte{20}, std::byte{30}, std::byte{0}});
  }
  scene.images.replacement.emplace();
  scene.images.replacement->variants = {fine};
  const dwe::assets::Image small = smallPictureOf(scene);
  REQUIRE(small.width == 2);
  REQUIRE(small.height == 1);
  CHECK(channel(small, 1, 2) == 30);
  CHECK(channel(small, 1, 3) == 255);
}

TEST_CASE("a map with no picture has no small one") {
  CHECK(smallPictureOf(MapSceneData{}).pixels.empty());
}
