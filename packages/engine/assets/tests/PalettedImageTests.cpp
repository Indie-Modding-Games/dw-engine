#include <FileSystem.hpp>
#include <PalettedImage.hpp>
#include <VirtualFileSystem.hpp>

#include <doctest/doctest.h>
#include <lodepng.h>

#include <cstddef>
#include <cstdint>
#include <format>
#include <string>
#include <string_view>
#include <vector>

#include "AssetsTestValues.hpp"

using dwe::assets::decodeExactPng;
using dwe::assets::MemoryFileSystem;
using dwe::assets::readPalettedImage;
using dwe::assets::testing::errorOf;
using dwe::assets::testing::idOf;
using dwe::assets::testing::mountedPacks;
using dwe::assets::testing::toBytes;

namespace {

constexpr std::string_view OnePalette = "palettes:\n- \"0000 7fff\"\n";
constexpr std::string_view TwoPalettes = "palettes:\n- \"0000 7fff\"\n- \"0000 001f\"\n";

std::vector<std::byte> twoIndicesPng() {
  lodepng::State state;
  for (LodePNGColorMode* mode : {&state.info_png.color, &state.info_raw}) {
    REQUIRE(lodepng_palette_add(mode, 0, 0, 0, 0) == 0);
    REQUIRE(lodepng_palette_add(mode, 255, 255, 255, 255) == 0);
    mode->colortype = LCT_PALETTE;
    mode->bitdepth = 8;
  }
  state.encoder.auto_convert = 0;
  std::vector<unsigned char> png;
  REQUIRE(lodepng::encode(png, std::vector<unsigned char>{0, 1}, 2, 1, state) == 0);
  return toBytes(png);
}

// A pack of this layer with one indexed image and its metadata.
void addPack(MemoryFileSystem& memory, std::string_view layer, std::string_view image,
             std::string_view meta) {
  memory.addFile("pack/pack.yaml", std::format("id: pack\nversion: 1.0.0\nlayer: {}\n", layer));
  memory.addFile(std::format("pack/{}.png", image), twoIndicesPng());
  memory.addFile(std::format("pack/{}_meta.yaml", image), meta);
}

} // namespace

TEST_CASE("a declared image is read with its indices and its only palette") {
  MemoryFileSystem memory;
  addPack(memory, "base", "effect/water_blit/texture", OnePalette);
  const auto files = mountedPacks(memory, {"pack"});
  const auto sheet = readPalettedImage(files, idOf("effect/water_blit/texture"));
  REQUIRE_MESSAGE(sheet.has_value(), errorOf(sheet));
  CHECK(sheet->indexed.indices == std::vector<std::uint8_t>{0, 1});
  CHECK(sheet->palettes == std::vector<std::vector<std::uint16_t>>{{0x0000, 0x7FFF}});
  CHECK(sheet->meta == OnePalette);
}

TEST_CASE("an image the cook would turn into a texture fails from its loose PNG too") {
  MemoryFileSystem memory;
  addPack(memory, "base", "texture/etcdat/undeclared", OnePalette);
  const auto files = mountedPacks(memory, {"pack"});
  const auto sheet = readPalettedImage(files, idOf("texture/etcdat/undeclared"));
  REQUIRE_FALSE(sheet.has_value());
  CHECK_MESSAGE(sheet.error().message.contains("PngOnlyImages"), sheet.error().message);
}

TEST_CASE("an undeclared image reads when its metadata keeps it as PNG, or in a mod") {
  MemoryFileSystem rows;
  addPack(rows, "base", "texture/etcdat/undeclared", TwoPalettes);
  const auto rowsRead =
      readPalettedImage(mountedPacks(rows, {"pack"}), idOf("texture/etcdat/undeclared"));
  REQUIRE_MESSAGE(rowsRead.has_value(), errorOf(rowsRead));
  CHECK(rowsRead->palettes.size() == 2);

  MemoryFileSystem mod;
  addPack(mod, "mods", "texture/etcdat/undeclared", OnePalette);
  const auto modRead =
      readPalettedImage(mountedPacks(mod, {"pack"}), idOf("texture/etcdat/undeclared"));
  CHECK_MESSAGE(modRead.has_value(), errorOf(modRead));
}

TEST_CASE("exact pixels are only read from a declared image") {
  const auto png = twoIndicesPng();
  const auto atlas = decodeExactPng(idOf("font/main"), png);
  REQUIRE_MESSAGE(atlas.has_value(), errorOf(atlas));
  CHECK(atlas->width == 2);
  CHECK_FALSE(decodeExactPng(idOf("ui/skins/pixel/cursor"), png).has_value());
  CHECK_FALSE(decodeExactPng(idOf("effect/water_blit/texture"), png).has_value());
}
