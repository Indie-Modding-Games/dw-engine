#include <doctest/doctest.h>

#include <array>
#include <cstddef>
#include <cstdint>
#include <ranges>
#include <utility>
#include <vector>

#include "death/death/EggIcon.hpp"
#include "death/death/EggSkin.hpp"

using dwe::app::BodyFace;

namespace {

BodyFace face(glm::vec3 a, glm::vec3 b, glm::vec3 c) {
  return BodyFace{.bone = 0, .index = 0, .count = 3, .corners = {a, b, c, glm::vec3{0.0F}}};
}

// Two halves: red on the left (u < 0.5), blue on the right.
dwe::assets::Image halvesSkin() {
  dwe::assets::Image skin{128, 64, std::vector<std::byte>(std::size_t{128} * 64 * 4)};
  for (std::size_t pixel = 0; pixel < std::size_t{128} * 64; ++pixel) {
    const bool left = pixel % 128 < 64;
    skin.pixels[(pixel * 4) + (left ? 0 : 2)] = std::byte{0xFF};
    skin.pixels[(pixel * 4) + 3] = std::byte{0xFF};
  }
  return skin;
}

// A diamond egg standing on the ground, 200 high and 160 wide.
dwe::assets::ModelData diamondEgg() {
  dwe::assets::ModelPrimitive primitive;
  for (const glm::vec3 corner :
       {glm::vec3{0.0F, 200.0F, 0.0F}, glm::vec3{0.0F, 0.0F, 0.0F}, glm::vec3{80.0F, 100.0F, 0.0F},
        glm::vec3{0.0F, 100.0F, 80.0F}, glm::vec3{-80.0F, 100.0F, 0.0F},
        glm::vec3{0.0F, 100.0F, -80.0F}}) {
    primitive.vertices.push_back({.position = corner});
  }
  for (std::uint32_t side = 0; side < 4; ++side) {
    const std::uint32_t from = 2 + side;
    const std::uint32_t to = 2 + ((side + 1) % 4);
    primitive.indices.insert(primitive.indices.end(), {0, from, to, 1, to, from});
  }
  dwe::assets::ModelData model;
  model.primitives.push_back(std::move(primitive));
  return model;
}

std::array<std::uint8_t, 4> pixelAt(const dwe::assets::Image& image, std::uint32_t column,
                                    std::uint32_t row) {
  const std::size_t at = ((std::size_t{row} * image.width) + column) * 4;
  return {std::to_integer<std::uint8_t>(image.pixels[at]),
          std::to_integer<std::uint8_t>(image.pixels[at + 1]),
          std::to_integer<std::uint8_t>(image.pixels[at + 2]),
          std::to_integer<std::uint8_t>(image.pixels[at + 3])};
}

} // namespace

TEST_CASE("species.md eggs: a skin wraps round the first egg like a world map") {
  std::vector<std::vector<BodyFace>> objects(dwe::app::EggPieceCount + 1);
  objects[0].push_back(face({0, 100, 50}, {10, 100, 50}, {0, 120, 50}));
  objects[0].push_back(face({-5, 100, -50}, {5, 100, -50}, {0, 120, -50}));
  objects[1].push_back(face({0, 200, 0}, {10, 190, 10}, {-10, 190, 10}));
  objects[2].push_back(face({0, 0, 0}, {10, 10, 10}, {-10, 10, 10}));
  objects.back().push_back(face({0, 300, 0}, {1, 300, 0}, {0, 301, 0}));
  const dwe::rhi::TextureId skin{.index = 7, .generation = 1};

  const auto pieces = dwe::app::skinEggPieces(objects, skin);
  REQUIRE(pieces.size() == dwe::app::EggPieceCount);
  const BodyFace& front = pieces[0][0];
  CHECK(front.texture == skin);
  CHECK(front.uvs[0].x == doctest::Approx(0.5));
  CHECK(front.uvs[0].y == doctest::Approx(0.5));
  CHECK(front.uvs[1].x > 0.5F);
  CHECK(front.uvs[2].y < 0.5F);
  // Across the back the corners stay together at the right edge, not spread over the whole skin.
  for (const glm::vec2 uv : pieces[0][1].uvs | std::views::take(3)) {
    CHECK(uv.x > 0.95F);
  }
  // A tip takes its face's turn.
  CHECK(pieces[1][0].uvs[0].x == doctest::Approx(0.5));
  CHECK(pieces[1][0].uvs[0].y == doctest::Approx(0.0));
  CHECK(pieces[2][0].uvs[0].y == doctest::Approx(1.0));
}

TEST_CASE("species.md eggs: the box icon of a skin is the egg from the front, outlined") {
  const dwe::assets::Image icon = dwe::app::paintEggIcon(diamondEgg(), halvesSkin());
  constexpr std::uint32_t Side = dwe::app::EggIconSide * dwe::app::EggIconTexel;
  REQUIRE(icon.width == Side);
  REQUIRE(icon.height == Side);
  CHECK(pixelAt(icon, 0, 0)[3] == 0);
  const std::uint32_t middle = Side / 2;
  const auto left = pixelAt(icon, middle - 15, middle);
  const auto right = pixelAt(icon, middle + 15, middle);
  CHECK(left[0] > left[2]);
  CHECK(right[2] > right[0]);
  std::uint32_t edge = 0;
  while (edge < middle && pixelAt(icon, edge, middle)[3] == 0) {
    ++edge;
  }
  CHECK(pixelAt(icon, edge, middle) == std::array<std::uint8_t, 4>{0, 0, 0, 255});
}

TEST_CASE("species.md eggs: the icon sheet has the disc's look, pixel art and a smooth drawing") {
  const dwe::assets::Image disc = dwe::app::paintEggIcon(diamondEgg(), halvesSkin());
  const dwe::assets::Image sheet = dwe::app::paintEggIconSheet(diamondEgg(), halvesSkin());
  REQUIRE(sheet.width == dwe::app::EggIconSheetWidth);
  REQUIRE(sheet.height == dwe::app::EggIconSheetHeight);
  CHECK(pixelAt(sheet, 40, 48) == pixelAt(disc, 40, 48));
  for (const dwe::app::EggIconPlace place : {dwe::app::PixelEggIcon, dwe::app::SmoothEggIcon}) {
    const std::uint32_t row = place.y + (place.side / 2);
    const auto left = pixelAt(sheet, place.x + (place.side * 2 / 5), row);
    const auto right = pixelAt(sheet, place.x + (place.side * 3 / 5), row);
    CHECK(left[0] > left[2]);
    CHECK(right[2] > right[0]);
    CHECK(left[3] == 255);
    CHECK(pixelAt(sheet, place.x, place.y)[3] == 0);
  }
}

TEST_CASE("species.md eggs: an egg without pixels leaves the drawn finishes empty") {
  const dwe::assets::Image sheet = dwe::app::paintEggIconSheet(diamondEgg(), {});
  CHECK(pixelAt(sheet, 192, 96)[3] == 0);
}
