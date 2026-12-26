#include <IndexedImage.hpp>
#include <MapImages.hpp>

#include <doctest/doctest.h>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <optional>
#include <vector>

#include "weather/FieldMist.hpp"
#include "weather/SoftMist.hpp"

using dwe::app::MistLayers;

namespace {

// The mist's layers after `frames` frames standing, the play time starting odd.
MistLayers standing(int frames) {
  MistLayers layers;
  for (int frame = 1; frame <= frames; ++frame) {
    layers.frame({0, 0}, frame % 2 == 0);
  }
  return layers;
}

float quadArea(const dwe::app::ScenePrim& prim) {
  const glm::vec2 size = prim.corners[3].offset - prim.corners[0].offset;
  return size.x * size.y;
}

// Dots of two greys, brighter from the top to the bottom, with a bright patch in the middle.
dwe::assets::Image dottedMist() {
  dwe::assets::Image picture{.width = 64, .height = 80, .pixels = {}};
  for (int y = 0; y < 80; ++y) {
    for (int x = 0; x < 64; ++x) {
      const bool patch = x >= 24 && x < 40 && y >= 32 && y < 48;
      const int grey = patch ? 230 : 60 + y + ((x + y) % 2 * 16);
      const auto value = static_cast<std::byte>(grey);
      picture.pixels.insert(picture.pixels.end(),
                            {value, value, value, std::byte{dwe::assets::SemiTransparentAlpha}});
    }
  }
  return picture;
}

int grey(const dwe::assets::Image& picture, std::size_t x, std::size_t y) {
  return std::to_integer<int>(picture.pixels[((y * picture.width) + x) * 4]);
}

struct Greys {
  double mean = 0.0;
  int top = 0;
  // The largest step from a row to the one under it, the last row's to the first one included.
  int step = 0;
};
Greys greysOf(const dwe::assets::Image& picture) {
  Greys out;
  for (std::size_t y = 0; y < picture.height; ++y) {
    for (std::size_t x = 0; x < picture.width; ++x) {
      const int here = grey(picture, x, y);
      out.mean += here;
      out.top = std::max(out.top, here);
      out.step = std::max(out.step, std::abs(here - grey(picture, x, (y + 1) % picture.height)));
    }
  }
  out.mean /= static_cast<double>(picture.width) * picture.height;
  return out;
}

} // namespace

TEST_CASE("the mist drifts a pixel every other frame, the back layer left and the front right") {
  // Measured on mist01: 100 frames standing move MIST_X_OFFSETS[0] -51 and MAIN_D_80134228[0] +51
  // (PLAYTIME_FRAMES 3460 to 3560), and the rows not at all; the pause menu does not stop it.
  const MistLayers layers = standing(100);
  CHECK(layers.backX()[0] == -0xA0 - 50);
  CHECK(layers.backX()[1] == -0xA0 - 50 + MistLayers::ScreenWidth);
  CHECK(layers.frontX()[0] == 0xA0 + 50);
  // 0xd2 + 0x140 reaches 0x1e0: one span back.
  CHECK(layers.frontX()[1] == 0xA0 + 50 + MistLayers::ScreenWidth - 0x280);
  CHECK(layers.rowsY()[0] == -0x78);
  CHECK(layers.rowsY()[1] == 0x78);
}

TEST_CASE("the back layer follows the camera, the front one 12/10 as fast, truncated each frame") {
  MistLayers layers;
  // An odd frame: no drift.
  layers.frame({0, 0}, false);
  // The camera moves 3 right and 47 down: the back layer and the rows move with the picture, the
  // front layer -3 * 12 / 10 = -3 (C truncates toward zero).
  layers.frame({3, 47}, false);
  CHECK(layers.backX()[0] == -0xA0 - 3);
  CHECK(layers.frontX()[0] == 0xA0 - 3);
  CHECK(layers.rowsY()[0] == -0x78 - 47);
  // 5 more: the front layer moves 6.
  layers.frame({8, 47}, false);
  CHECK(layers.backX()[0] == -0xA0 - 8);
  CHECK(layers.frontX()[0] == 0xA0 - 3 - 6);
  // Back to where it was in one frame: +8 and +9.
  layers.frame({0, 47}, false);
  CHECK(layers.backX()[0] == -0xA0);
  CHECK(layers.frontX()[0] == 0xA0 - 9 + 9);
  CHECK(layers.camera() == glm::ivec2{0, 47});
}

TEST_CASE("each edge goes one span back at its limit, as renderMist wraps it") {
  MistLayers layers;
  layers.frame({0, 0}, false);
  // The back layer's left edge passes 0xa0: 640 back.
  layers.frame({-0x150, 0}, false);
  CHECK(layers.backX()[0] == -0xA0 + 0x150 - 0x280);
  // The front one: 0xa0 + 0x150 * 12 / 10 = 0xa0 + 403 >= 0x1e0.
  CHECK(layers.frontX()[0] == 0xA0 + 403 - 0x280);
  // The rows' top edge under -0x167: 480 on.
  layers.frame({-0x150, 0x100}, false);
  CHECK(layers.rowsY()[0] == -0x78 - 0x100 + 0x1E0);
  // A frame on another map keeps only the camera.
  layers.keepCamera({500, 500});
  CHECK(layers.camera() == glm::ivec2{500, 500});
  CHECK(layers.rowsY()[0] == -0x78 - 0x100 + 0x1E0);
}

TEST_CASE("the layers cover the original's screen with quads cut to it, the front one mirrored") {
  const MistLayers layers = standing(10);
  const dwe::app::MistTextures textures{.back = dwe::rhi::TextureId{1},
                                        .front = dwe::rhi::TextureId{2}};
  const glm::vec2 areaMin{-160.0F, -120.0F};
  const glm::vec2 areaMax{160.0F, 120.0F};
  const auto prims = dwe::app::mistPrims(layers, textures, glm::vec2{0.0F}, areaMin, areaMax);
  float front = 0.0F;
  float back = 0.0F;
  bool frontFirst = true;
  bool seenBack = false;
  for (const dwe::app::ScenePrim& prim : prims) {
    CHECK(prim.blend == dwe::app::ScenePrimBlend::Additive);
    CHECK(prim.stpMask);
    for (const auto& corner : prim.corners) {
      CHECK(corner.offset.x >= areaMin.x);
      CHECK(corner.offset.x <= areaMax.x);
      CHECK(corner.offset.y >= areaMin.y);
      CHECK(corner.offset.y <= areaMax.y);
    }
    if (prim.texture.index == 2) {
      frontFirst = frontFirst && !seenBack;
      front += quadArea(prim);
      // 0x50 at full strength; mirrored: the left corners read the larger u.
      CHECK(prim.color.r == doctest::Approx(0.625F));
      CHECK(prim.color.a == doctest::Approx(1.0F));
      CHECK(prim.corners[0].uv.x > prim.corners[1].uv.x);
    } else {
      seenBack = true;
      back += quadArea(prim);
      // B + F / 4 at 0x96.
      CHECK(prim.color.r == doctest::Approx(0x96 / 128.0F));
      CHECK(prim.color.a == doctest::Approx(0.25F));
      CHECK(prim.corners[0].uv.x < prim.corners[1].uv.x);
    }
  }
  CHECK(frontFirst);
  CHECK(front == doctest::Approx(320.0F * 240.0F));
  CHECK(back == doctest::Approx(320.0F * 240.0F));
  // Off the phase two quads a side; the rows sit on the screen's edges: one row.
  CHECK(prims.size() == 4);
}

TEST_CASE("a wider window shows the mist repeated to its edges, and no layer without texture") {
  const MistLayers layers = standing(3);
  const glm::vec2 areaMin{-300.0F, -120.0F};
  const glm::vec2 areaMax{300.0F, 120.0F};
  const auto prims =
      dwe::app::mistPrims(layers, {.back = dwe::rhi::TextureId{1}, .front = std::nullopt},
                          glm::vec2{7.5F, -2.0F}, areaMin, areaMax);
  float area = 0.0F;
  for (const dwe::app::ScenePrim& prim : prims) {
    CHECK(prim.texture.index == 1);
    // The original's picture keeps its hard texels.
    CHECK(prim.sampler == dwe::rhi::SamplerKind::NearestClamp);
    area += quadArea(prim);
  }
  CHECK(area == doctest::Approx(600.0F * 240.0F));
  // A quad's texels match its place: the back layer's left edge, shifted, reads u 0.
  const float left = static_cast<float>(layers.backX()[0]) + 7.5F;
  for (const dwe::app::ScenePrim& prim : prims) {
    const float u = prim.corners[0].uv.x * 256.0F / 255.0F;
    const float x = prim.corners[0].offset.x;
    const float into = std::fmod(std::fmod(x - left, 320.0F) + 320.0F, 320.0F);
    CHECK(u == doctest::Approx(into / 320.0F).epsilon(1e-4));
  }
  CHECK(dwe::app::mistPrims(layers, {}, glm::vec2{0.0F}, areaMin, areaMax).empty());
}

TEST_CASE("the mist's picture is the 4-bit page at 0x2c0 with a palette of the first one's CLUT") {
  dwe::assets::MapImages images;
  dwe::assets::MapTexturePage page;
  page.bitsPerPixel = 4;
  page.vramX = 0x2C0;
  page.clutRow = 486;
  page.image.width = 256;
  page.image.height = 256;
  page.image.indices.assign(std::size_t{256} * 256, 0);
  page.image.indices[0] = 1;
  page.image.indices[(199 * 256) + 255] = 2;
  // Palette 0: colour 1 with STP (0xd294), colour 2 without; palette 1 all transparent.
  std::vector<dwe::assets::PaletteColor> first(16);
  first[1] = dwe::assets::colorFromOriginal(0xD294);
  first[2] = dwe::assets::colorFromOriginal(0x7FFF);
  page.cluts = {first, std::vector<dwe::assets::PaletteColor>(16)};
  images.pages.push_back(page);

  const auto picture = dwe::app::mistImage(images, 0);
  REQUIRE(picture.has_value());
  CHECK(picture->width == 256);
  CHECK(picture->height == 200);
  CHECK(picture->pixels[3] == std::byte{dwe::assets::SemiTransparentAlpha});
  CHECK(picture->pixels[7] == std::byte{0});
  const std::size_t last = ((std::size_t{199} * 256) + 255) * 4;
  CHECK(picture->pixels[last + 3] == std::byte{0xFF});
  CHECK(dwe::app::mistImage(images, 1).has_value());
  CHECK_FALSE(dwe::app::mistImage(images, 2).has_value());
  // No page at 0x2c0: no mist.
  images.pages.front().vramX = 0x280;
  CHECK_FALSE(dwe::app::mistImage(images, 0).has_value());
}

TEST_CASE("a finished picture's mist has no dots and no line, as bright as the original's") {
  const dwe::assets::Image dotted = dottedMist();
  const dwe::assets::Image soft = dwe::app::softMist(dotted);
  REQUIRE(soft.pixels.size() == dotted.pixels.size());
  const Greys before = greysOf(dotted);
  const Greys after = greysOf(soft);
  CHECK(after.mean == doctest::Approx(before.mean).epsilon(0.005));
  CHECK(after.top == before.top);
  CHECK(std::abs(grey(dotted, 5, 0) - grey(dotted, 5, 79)) > 60);
  CHECK(std::abs(grey(soft, 5, 0) - grey(soft, 5, 79)) <= 2);
  CHECK(std::abs(grey(soft, 5, 20) - grey(soft, 6, 20)) <= 1);
  CHECK(after.step < before.step);
  // Every texel is mixed, as the original's.
  CHECK(soft.pixels[3] == std::byte{dwe::assets::SemiTransparentAlpha});

  dwe::assets::Image opaque = dotted;
  opaque.pixels[3] = std::byte{255};
  CHECK(dwe::app::softMist(opaque).pixels == opaque.pixels);
}

TEST_CASE("the soft mist is read smoothly and whole, where the original's is") {
  const MistLayers layers = standing(3);
  const glm::vec2 areaMin{-300.0F, -120.0F};
  const glm::vec2 areaMax{300.0F, 120.0F};
  dwe::app::MistTextures textures{.back = dwe::rhi::TextureId{1}, .front = dwe::rhi::TextureId{2}};
  const auto hard = dwe::app::mistPrims(layers, textures, glm::vec2{0.0F}, areaMin, areaMax);
  textures.soft = true;
  const auto soft = dwe::app::mistPrims(layers, textures, glm::vec2{0.0F}, areaMin, areaMax);
  REQUIRE(soft.size() == hard.size());
  for (std::size_t prim = 0; prim < soft.size(); ++prim) {
    CHECK(soft[prim].sampler == dwe::rhi::SamplerKind::LinearRepeat);
    CHECK(soft[prim].blend == dwe::app::ScenePrimBlend::Additive);
    CHECK(soft[prim].color == hard[prim].color);
    CHECK(soft[prim].corners[0].offset == hard[prim].corners[0].offset);
    CHECK(soft[prim].corners[0].uv.x ==
          doctest::Approx(hard[prim].corners[0].uv.x * 256.0F / 255.0F));
  }
}

TEST_CASE("a mist lightens with one share and is added with the other") {
  const MistLayers layers = standing(3);
  const glm::vec2 areaMin{-300.0F, -120.0F};
  const glm::vec2 areaMax{300.0F, 120.0F};
  dwe::app::MistTextures textures{
      .back = std::nullopt, .front = dwe::rhi::TextureId{2}, .soft = true};
  const auto added = dwe::app::mistPrims(layers, textures, glm::vec2{0.0F}, areaMin, areaMax);
  textures.frontShare = {.added = glm::vec3{0.0F}, .screen = glm::vec3{1.0F}};
  const auto whole = dwe::app::mistPrims(layers, textures, glm::vec2{0.0F}, areaMin, areaMax);
  REQUIRE(whole.size() == added.size());
  CHECK(whole[0].blend == dwe::app::ScenePrimBlend::Screen);
  CHECK(whole[0].color == added[0].color);

  textures.frontShare = {.added = glm::vec3{0.75F}, .screen = glm::vec3{0.25F}};
  const auto mixed = dwe::app::mistPrims(layers, textures, glm::vec2{0.0F}, areaMin, areaMax);
  REQUIRE(mixed.size() == 2 * added.size());
  CHECK(mixed[0].blend == dwe::app::ScenePrimBlend::Additive);
  CHECK(mixed[0].color.r == doctest::Approx(added[0].color.r * 0.75F));
  CHECK(mixed[1].blend == dwe::app::ScenePrimBlend::Screen);
  CHECK(mixed[1].color.r == doctest::Approx(added[0].color.r * 0.25F));
}

TEST_CASE("grey air lightens by day and thins at night, and a coloured smoke is always added") {
  const auto day = dwe::app::mistShare(1.0F, 0.0F);
  CHECK(day.added == glm::vec3{0.0F});
  CHECK(day.screen.g == 1.0F);
  CHECK(day.screen.r > day.screen.b);
  const auto night = dwe::app::mistShare(1.0F, 1.0F);
  CHECK(night.screen == glm::vec3{0.0F});
  CHECK(night.added.b < 0.4F);
  CHECK(night.added.r < night.added.b);
  for (const float hour : {0.0F, 0.5F, 1.0F}) {
    CHECK(dwe::app::mistShare(0.0F, hour).added == glm::vec3{1.0F});
    CHECK(dwe::app::mistShare(0.0F, hour).screen == glm::vec3{0.0F});
  }
}

TEST_CASE("how grey a mist is") {
  dwe::assets::Image air{.width = 2, .height = 1, .pixels = {}};
  const auto texel = [&air](int red, int green, int blue) {
    for (const int value : {red, green, blue, 128}) {
      air.pixels.push_back(static_cast<std::byte>(value));
    }
  };
  texel(100, 100, 100);
  texel(200, 200, 200);
  CHECK(dwe::app::mistGrey(air) == doctest::Approx(1.0F));
  air.pixels.clear();
  texel(200, 105, 110);
  texel(200, 105, 110);
  CHECK(dwe::app::mistGrey(air) == 0.0F);
  CHECK(dwe::app::mistGrey({}) == 0.0F);
}
