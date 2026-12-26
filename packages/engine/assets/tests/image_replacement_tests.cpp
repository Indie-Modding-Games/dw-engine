#include <AssetsImage.hpp>
#include <AssetsImageReplacement.hpp>
#include <FileSystem.hpp>
#include <MapImages.hpp>
#include <VirtualFileSystem.hpp>

#include <doctest/doctest.h>
#include <lodepng.h>

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "AssetsTestValues.hpp"

using dwe::assets::Image;
using dwe::assets::MapArt;
using dwe::assets::MapImages;
using dwe::assets::MemoryFileSystem;

namespace {

using dwe::assets::testing::errorOf;

// An 8-bit palette PNG whose pixels are all `index`; palette entry e is red e, opaque. Index 0 is
// opaque black, which the map loader reads as semi-transparent.
std::vector<std::byte> replacementPalettePng(unsigned width, unsigned height, unsigned char index) {
  lodepng::State state;
  for (unsigned entry = 0; entry < 8; ++entry) {
    const auto value = static_cast<unsigned char>(entry);
    REQUIRE(lodepng_palette_add(&state.info_png.color, value, 0, 0, 255) == 0);
    REQUIRE(lodepng_palette_add(&state.info_raw, value, 0, 0, 255) == 0);
  }
  state.info_png.color.colortype = LCT_PALETTE;
  state.info_png.color.bitdepth = 8;
  state.info_raw.colortype = LCT_PALETTE;
  state.info_raw.bitdepth = 8;
  state.encoder.auto_convert = 0;
  std::vector<unsigned char> png;
  REQUIRE(lodepng::encode(png, std::vector<unsigned char>(std::size_t{width} * height, index),
                          width, height, state) == 0);
  std::vector<std::byte> bytes(png.size());
  for (std::size_t at = 0; at < png.size(); ++at) {
    bytes[at] = std::byte{png[at]};
  }
  return bytes;
}

// An RGBA PNG of one colour, alpha 255, as an image editor saves a redrawn or upscaled image.
std::vector<std::byte> rgbaPng(std::uint32_t width, std::uint32_t height, std::uint8_t green) {
  Image image{.width = width, .height = height, .pixels = {}};
  for (std::size_t pixel = 0; pixel < std::size_t{width} * height; ++pixel) {
    for (const std::uint8_t channel :
         {std::uint8_t{10}, green, std::uint8_t{30}, std::uint8_t{255}}) {
      image.pixels.push_back(std::byte{channel});
    }
  }
  auto png = dwe::assets::encodePng(image);
  REQUIRE(png.has_value());
  return *png;
}

constexpr std::string_view ReplacementPageMeta =
    "image_rect:\n  x: 384\n  y: 0\nclut_rect:\n  x: 0\n  y: 480\npalettes: []\n";

// The base files of map "m" (2 x 1 tiles): day and night backgrounds of index 3, the left tile's
// first texel index 0 (semi-transparent), and one texture page.
void addBase(MemoryFileSystem& memory) {
  memory.addFile("base/pack.yaml", "id: base\nversion: 1.0.0\nlayer: base\n");
  memory.addFile("base/map/m/background_day.png", replacementPalettePng(256, 128, 3));
  memory.addFile("base/map/m/background_night.png", replacementPalettePng(256, 128, 3));
  memory.addFile("base/map/m/texture8/000.png", replacementPalettePng(256, 256, 1));
  memory.addFile("base/map/m/texture8/000_meta.yaml", ReplacementPageMeta);
}

void addArtPack(MemoryFileSystem& memory) {
  memory.addFile("art/pack.yaml", "id: maps_art\nversion: 1.0.0\nlayer: mods\nstyle: map_art\n");
  memory.addFile("art/map/m/background_day.png", rgbaPng(512, 256, 150));
  memory.addFile("art/style/map_art/retail.png", rgbaPng(16, 8, 150));
}

dwe::core::Result<MapImages> loadStacked(const MemoryFileSystem& memory,
                                         const std::vector<std::filesystem::path>& roots,
                                         MapArt art) {
  auto vfs = dwe::assets::VirtualFileSystem::mount(memory, roots);
  REQUIRE_MESSAGE(vfs.has_value(), errorOf(vfs));
  dwe::assets::MapDocument document;
  document.id = "m";
  document.tiles = {.width = 2, .height = 1, .cells = {0, 1}};
  document.assets = dwe::assets::findMapAssets(*vfs, "m");
  return dwe::assets::loadMapImages(*vfs, document, art);
}

dwe::core::Result<MapImages> loadWithPlayerPack(MemoryFileSystem& memory) {
  memory.addFile("mine/pack.yaml", "id: custom_images\nversion: 1.0.0\nlayer: user\n");
  return loadStacked(memory, {"base", "mine"}, MapArt::Classic);
}

std::uint8_t channelAt(const Image& image, std::uint32_t x, std::uint32_t y, std::size_t channel) {
  return std::to_integer<std::uint8_t>(
      image.pixels.at((((std::size_t{y} * image.width) + x) * 4) + channel));
}

} // namespace

TEST_CASE("a replacement is a whole number of times larger, the same on both axes") {
  using dwe::assets::replacementScale;
  CHECK(replacementScale(256, 128, 256, 128) == 1U);
  CHECK(replacementScale(256, 128, 512, 256) == 2U);
  CHECK(replacementScale(256, 128, 1024, 512) == 4U);
  CHECK(replacementScale(256, 128, 2048, 1024) == 8U);
  CHECK_FALSE(replacementScale(256, 128, 4096, 2048).has_value());
  CHECK_FALSE(replacementScale(256, 128, 512, 300).has_value());
  CHECK_FALSE(replacementScale(256, 128, 512, 128).has_value());
  CHECK_FALSE(replacementScale(256, 128, 384, 192).has_value());
  CHECK_FALSE(replacementScale(256, 128, 128, 64).has_value());
  CHECK_FALSE(replacementScale(0, 128, 0, 128).has_value());
}

TEST_CASE("the replacement of one palette of an image is named after it") {
  const auto image = dwe::assets::AssetId::parse("texture/etcdat/fi_info");
  REQUIRE(image.has_value());
  const auto id = dwe::assets::paletteImageId(*image, 12);
  REQUIRE(id.has_value());
  CHECK(id->str() == "texture/etcdat/fi_info_palette12");
}

TEST_CASE("a player's background twice as large replaces it and keeps the game's data") {
  MemoryFileSystem memory;
  addBase(memory);
  memory.addFile("mine/map/m/background_day.png", rgbaPng(512, 256, 200));
  const auto images = loadWithPlayerPack(memory);
  REQUIRE_MESSAGE(images.has_value(), errorOf(images));
  // The game's indices and palettes are still the base's.
  CHECK(images->background.width == 256);
  CHECK(images->backgroundPalettes.size() == 2);
  REQUIRE(images->replacement.has_value());
  CHECK(images->replacement->scale == 2);
  REQUIRE(images->replacement->variants.size() == 2);
  const Image& day = images->replacement->variants[0];
  CHECK(day.width == 512);
  CHECK(day.height == 256);
  CHECK(channelAt(day, 100, 100, 1) == 200);
  CHECK(channelAt(day, 100, 100, 3) == 255);
  // The night has no image of its own: the base's, enlarged, red 3 from its palette.
  const Image& night = images->replacement->variants[1];
  CHECK(night.width == 512);
  CHECK(channelAt(night, 511, 255, 0) == 3);
}

TEST_CASE("a replacement takes the class of the background texel under each pixel") {
  MemoryFileSystem memory;
  addBase(memory);
  // Index 0 is opaque black in the base's palette: semi-transparent once loaded.
  memory.addFile("base/map/m/background_day.png", replacementPalettePng(256, 128, 0));
  memory.addFile("base/map/m/background_night.png", replacementPalettePng(256, 128, 0));
  memory.addFile("mine/map/m/background_day.png", rgbaPng(512, 256, 200));
  const auto images = loadWithPlayerPack(memory);
  REQUIRE_MESSAGE(images.has_value(), errorOf(images));
  REQUIRE(images->replacement.has_value());
  CHECK(channelAt(images->replacement->variants[0], 7, 9, 3) == dwe::assets::SemiTransparentAlpha);
}

TEST_CASE("a player's background that does not fit is left out and the game's is drawn") {
  MemoryFileSystem memory;
  addBase(memory);
  SUBCASE("another aspect ratio") {
    memory.addFile("mine/map/m/background_day.png", rgbaPng(512, 200, 200));
  }
  SUBCASE("not a whole number of times larger") {
    memory.addFile("mine/map/m/background_day.png", rgbaPng(384, 192, 200));
  }
  SUBCASE("not a PNG") {
    memory.addFile("mine/map/m/background_day.png", "not an image");
  }
  const auto images = loadWithPlayerPack(memory);
  REQUIRE_MESSAGE(images.has_value(), errorOf(images));
  CHECK_FALSE(images->replacement.has_value());
  CHECK(images->background.width == 256);
}

TEST_CASE("the variants of a replacement share one scale") {
  MemoryFileSystem memory;
  addBase(memory);
  memory.addFile("mine/map/m/background_day.png", rgbaPng(512, 256, 200));
  memory.addFile("mine/map/m/background_night.png", rgbaPng(1024, 512, 100));
  const auto images = loadWithPlayerPack(memory);
  REQUIRE_MESSAGE(images.has_value(), errorOf(images));
  REQUIRE(images->replacement.has_value());
  CHECK(images->replacement->scale == 2);
  // The night's 4x image is left out: the base's night, enlarged twice.
  CHECK(channelAt(images->replacement->variants[1], 0, 0, 1) == 0);
}

TEST_CASE("a player's image of a texture page never breaks the map") {
  MemoryFileSystem memory;
  addBase(memory);
  memory.addFile("mine/map/m/texture8/000.png", rgbaPng(512, 512, 200));
  const auto images = loadWithPlayerPack(memory);
  REQUIRE_MESSAGE(images.has_value(), errorOf(images));
  CHECK_FALSE(images->replacement.has_value());
  CHECK(images->pages.size() == 1);
}

TEST_CASE("a map art pack draws a map again only in its style and with every background") {
  MemoryFileSystem memory;
  addBase(memory);
  addArtPack(memory);
  const auto half = loadStacked(memory, {"base", "art"}, MapArt::Retail);
  REQUIRE_MESSAGE(half.has_value(), errorOf(half));
  CHECK_FALSE(half->replacement.has_value());

  memory.addFile("art/map/m/background_night.png", rgbaPng(512, 256, 60));
  const auto renewed = loadStacked(memory, {"base", "art"}, MapArt::Retail);
  REQUIRE_MESSAGE(renewed.has_value(), errorOf(renewed));
  REQUIRE(renewed->replacement.has_value());
  CHECK(channelAt(renewed->replacement->variants[0], 5, 5, 1) == 150);
  CHECK(channelAt(renewed->replacement->variants[1], 5, 5, 1) == 60);
  const auto classic = loadStacked(memory, {"base", "art"}, MapArt::Classic);
  REQUIRE_MESSAGE(classic.has_value(), errorOf(classic));
  CHECK_FALSE(classic->replacement.has_value());
  CHECK(classic->background.width == 256);

  memory.addFile("art/map/m/background_night.png", rgbaPng(1024, 512, 60));
  const auto uneven = loadStacked(memory, {"base", "art"}, MapArt::Retail);
  REQUIRE_MESSAGE(uneven.has_value(), errorOf(uneven));
  CHECK_FALSE(uneven->replacement.has_value());
}

TEST_CASE("the player's own background wins over a map art pack's") {
  MemoryFileSystem memory;
  addBase(memory);
  addArtPack(memory);
  memory.addFile("art/map/m/background_night.png", rgbaPng(512, 256, 60));
  memory.addFile("mine/pack.yaml", "id: custom_images\nversion: 1.0.0\nlayer: user\n");
  memory.addFile("mine/map/m/background_day.png", rgbaPng(512, 256, 200));
  const auto images = loadStacked(memory, {"base", "art", "mine"}, MapArt::Retail);
  REQUIRE_MESSAGE(images.has_value(), errorOf(images));
  REQUIRE(images->replacement.has_value());
  CHECK(channelAt(images->replacement->variants[0], 5, 5, 1) == 200);
}

TEST_CASE("a map's picture is finished when the pack it is drawn from says so") {
  MemoryFileSystem memory;
  addBase(memory);
  addArtPack(memory);
  memory.addFile("art/pack.yaml", "id: maps_art\nversion: 1.0.0\nlayer: mods\nstyle: map_art\n"
                                  "api: \"1.9\"\n");
  memory.addFile("art/data/map_pictures.yaml", "finished: true\n");
  memory.addFile("art/map/m/background_night.png", rgbaPng(512, 256, 60));
  memory.addFile("mine/pack.yaml", "id: custom_images\nversion: 1.0.0\nlayer: user\n");
  memory.addFile("mine/map/m/background_day.png", rgbaPng(512, 256, 200));
  memory.addFile("land/pack.yaml", "id: land\nversion: 1.0.0\nlayer: mods\napi: \"1.9\"\n");
  memory.addFile("land/data/map_pictures.yaml", "finished: true\n");
  memory.addFile("land/map/m/background_day.png", replacementPalettePng(256, 128, 2));
  memory.addFile("land/map/m/background_night.png", replacementPalettePng(256, 128, 2));
  const auto finished = [&](const std::vector<std::filesystem::path>& roots, MapArt art) {
    const auto images = loadStacked(memory, roots, art);
    REQUIRE_MESSAGE(images.has_value(), errorOf(images));
    return images->finished;
  };
  CHECK_FALSE(finished({"base", "art"}, MapArt::Classic));
  CHECK(finished({"base", "art"}, MapArt::Retail));
  CHECK_FALSE(finished({"base", "art", "mine"}, MapArt::Retail));
  CHECK(finished({"base", "land"}, MapArt::Classic));
}

TEST_CASE("a style pack overrides no asset; only its previews are assets") {
  MemoryFileSystem memory;
  addBase(memory);
  addArtPack(memory);
  const auto vfs = dwe::assets::VirtualFileSystem::mount(
      memory, std::vector<std::filesystem::path>{"base", "art"});
  REQUIRE_MESSAGE(vfs.has_value(), errorOf(vfs));
  const auto day = dwe::assets::AssetId::parse("map/m/background_day");
  const auto preview = dwe::assets::AssetId::parse("style/map_art/retail");
  REQUIRE(day.has_value());
  REQUIRE(preview.has_value());
  CHECK(vfs->resolve(*day)->packId == "base");
  REQUIRE(vfs->styled(*day, dwe::assets::MapArtStyle) != nullptr);
  CHECK(vfs->styled(*day, dwe::assets::MapArtStyle)->packId == "maps_art");
  CHECK(vfs->styled(*day, "clip_art") == nullptr);
  CHECK(vfs->without({}).styled(*day, dwe::assets::MapArtStyle) != nullptr);
  CHECK(vfs->without(std::vector<std::string>{"maps_art"}).styled(*day, dwe::assets::MapArtStyle) ==
        nullptr);
  CHECK(vfs->resolve(*preview) != nullptr);
}
