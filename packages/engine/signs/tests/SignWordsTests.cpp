#include <CoreMath.hpp>
#include <FileSystem.hpp>
#include <MapSigns.hpp>
#include <SignWords.hpp>
#include <VirtualFileSystem.hpp>

#include <doctest/doctest.h>

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <string>
#include <string_view>
#include <vector>

#include "SignPainterFixture.hpp"

using namespace dwe;
using namespace dwe::signs;
using namespace dwe::signs::testing;

namespace {

SignResources open() {
  return {.text = [](std::string_view) { return std::string{"OPEN"}; },
          .font = [](std::string_view) { return &boldFont(); }};
}

// A picture of one colour, its right half of another.
assets::Image halves(std::uint32_t width, std::uint32_t height, std::uint8_t left,
                     std::uint8_t right) {
  assets::Image image{.width = width, .height = height, .pixels = {}};
  for (std::uint32_t at = 0; at < width * height; ++at) {
    const auto value = static_cast<std::byte>(at % width < width / 2 ? left : right);
    image.pixels.insert(image.pixels.end(), {value, value, value, std::byte{255}});
  }
  return image;
}

// How many pixels of the sheet have ink in some rows, left or right of its middle.
std::size_t inkIn(const assets::Image& sheet, std::uint32_t top, std::uint32_t bottom, bool right) {
  std::size_t ink = 0;
  for (std::uint32_t y = top; y < bottom; ++y) {
    for (std::uint32_t x = 0; x < sheet.width; ++x) {
      const std::size_t slot = ((static_cast<std::size_t>(y) * sheet.width) + x) * 4;
      ink += (x >= sheet.width / 2) == right && sheet.pixels[slot + 3] != std::byte{0} ? 1 : 0;
    }
  }
  return ink;
}

constexpr PixelRect Board{.x = 8, .y = 4, .width = 48, .height = 24};

} // namespace

TEST_CASE("words are drawn one under another, at the pictures' scale") {
  const std::vector<Sign> signs{textSign(Board),
                                textSign({.x = 0, .y = 0, .width = 20, .height = 10})};
  const assets::Image sheet = paintWords(signs, open(), {.day = {}, .scale = 2});

  CHECK(sheet.width == 96);
  CHECK(sheet.height == 68);
  CHECK(inkIn(sheet, 0, 48, false) > 80);
  CHECK(inkIn(sheet, 48, 68, false) > 10);
}

TEST_CASE("words keep to the colour of the ground they are written on") {
  Sign sign = textSign(Board);
  sign.style.on =
      SignGround{.color = {.red = 30, .green = 30, .blue = 30, .alpha = 255}, .tolerance = 20};
  // The map is 64 wide, so the board's middle is the picture's.
  const WordsGround ground{.day = halves(128, 64, 30, 200), .dayScale = 2.0F, .scale = 2};
  const assets::Image sheet = paintWords(std::vector{sign}, open(), ground);

  CHECK(inkIn(sheet, 0, sheet.height, false) > 80);
  CHECK(inkIn(sheet, 0, sheet.height, true) == 0);
}

TEST_CASE("each sign gets a piece over its board, or one for each sprite it shows with") {
  Sign board = textSign(Board);
  Sign plate = textSign({.x = 10, .y = 40, .width = 20, .height = 10});
  plate.target.objects = {5, 7};
  plate.style.lit = true;
  assets::MapLayerImages layers;
  addWords(layers, std::vector{board, plate}, {.width = 1, .height = 1, .pixels = {}});

  CHECK(layers.find(WordsPicture) != nullptr);
  const auto& pieces = layers.layers.pieces;
  REQUIRE(pieces.size() == 3);
  CHECK(pieces[0].position == glm::vec2{8, 4});
  CHECK(pieces[0].from == glm::vec2{0, 0});
  CHECK_FALSE(pieces[0].tie.object.has_value());
  CHECK_FALSE(pieces[0].glow);
  CHECK(pieces[1].tie.object == 5);
  CHECK(pieces[2].tie.object == 7);
  CHECK(pieces[2].from == glm::vec2{0, 24});
  CHECK(pieces[2].glow);
}

TEST_CASE("words come from the packs of the renewed art and not from the others") {
  constexpr std::string_view Signs = "signs:\n  - {id: a, region: [0, 0, 9, 9], text: t}\n";
  assets::MemoryFileSystem memory;
  memory.addFile("base/pack.yaml", "id: base\nversion: 1.0.0\nlayer: base\n");
  memory.addFile("base/signs/m.yaml", Signs);
  memory.addFile("base/signs/other.yaml", Signs);
  memory.addFile("art/pack.yaml", "id: art\nversion: 1.0.0\nlayer: mods\nstyle: map_art\n");
  memory.addFile("art/signs/m.yaml", "signs:\n  - {id: words, region: [0, 0, 9, 9], text: t}\n");
  const std::vector<std::filesystem::path> roots{"base", "art"};
  const auto files = assets::VirtualFileSystem::mount(memory, roots);
  REQUIRE_MESSAGE(files.has_value(), files.error().message);
  const MapSigns signs{*files};

  REQUIRE(signs.words("m").signs.size() == 1);
  CHECK(signs.words("m").signs[0].id == "words");
  CHECK(signs.words("other").signs.empty());
  REQUIRE(signs.overlay("m", "en").signs.size() == 1);
  CHECK(signs.overlay("m", "en").signs[0].id == "a");
}
