#include <FileSystem.hpp>
#include <MapImages.hpp>
#include <MapSigns.hpp>
#include <SignsSignPainter.hpp>
#include <VirtualFileSystem.hpp>

#include <doctest/doctest.h>

#include <cstdint>
#include <filesystem>
#include <memory>
#include <string>
#include <vector>

#include "SignPainterFixture.hpp"

using namespace dwe::signs;
using namespace dwe::signs::testing;
using dwe::assets::MapImages;

TEST_CASE("painted signs come back as patches that give the same images again") {
  MapImages images;
  images.background = filled(64, 32, 0);
  images.backgroundPalettes = {testPalette()};
  dwe::assets::MapTexturePage page{
      .bitsPerPixel = 8,
      .vramX =
          dwe::assets::MapVramLayout::FirstPageX + dwe::assets::MapVramLayout::EightBitPageWidth,
      .vramY = 0,
      .clutRow = 0,
      .image = filled(256, 256, 0),
      .cluts = {},
  };
  images.pages.push_back(page);

  std::vector<Sign> signs;
  Sign onBackground = textSign({.x = 4, .y = 4, .width = 40, .height = 20});
  onBackground.id = "background";
  onBackground.text = "signs.open";
  signs.push_back(onBackground);
  Sign onPage = textSign({.x = 10, .y = 10, .width = 40, .height = 20});
  onPage.id = "page";
  onPage.text = "signs.sale";
  onPage.target = {.kind = SignTarget::Kind::Page, .bitsPerPixel = 8, .page = 1, .clut = -1};
  signs.push_back(onPage);
  Sign missing = onPage;
  missing.id = "missing";
  missing.target.page = 5;
  signs.push_back(missing);

  const SignResources resources{
      .text = [](std::string_view key) { return key == "signs.open" ? "OPEN" : "SALE"; },
      .font = [](std::string_view) { return &boldFont(); },
  };
  const PaintedSigns painted = paintSigns(images, signs, resources);
  REQUIRE(painted.patches.size() == 2);
  REQUIRE(painted.warnings.size() == 1);
  CHECK(painted.warnings.front().contains("page 5"));

  MapImages patched = images;
  applySignPatches(patched, painted.patches, {});
  CHECK(countOf(patched.background, 1) > 0);
  CHECK(countOf(patched.pages.front().image, 1) > 0);
  // Applying again over the patched images changes nothing.
  MapImages again = patched;
  applySignPatches(again, painted.patches, {});
  CHECK(again.background.indices == patched.background.indices);
  CHECK(again.pages.front().image.indices == patched.pages.front().image.indices);
}

TEST_CASE("a background sign is painted into the sprites cut from the background over it") {
  MapImages images;
  images.background = filled(64, 32, 0);
  images.backgroundPalettes = {testPalette()};
  dwe::assets::MapTexturePage page{
      .bitsPerPixel = 8,
      .vramX = dwe::assets::MapVramLayout::FirstPageX,
      .vramY = 0,
      .clutRow = 0,
      .image = filled(256, 256, 0),
      .cluts = {},
  };
  // The sprite copies the background but for one texel of its own (an object in front).
  constexpr std::int32_t TexX = 16;
  constexpr std::int32_t TexY = 8;
  page.image.indices[((TexY + 10) * 256) + TexX + 20] = 3;
  images.pages.push_back(page);
  dwe::assets::MapObjects objects;
  objects.sprites.push_back({.texX = TexX,
                             .texY = TexY,
                             .width = 40,
                             .height = 20,
                             .position = {},
                             .clut = -1,
                             .transparency = 0});
  objects.instances.push_back({.frames = {{.sprite = 0, .time = 0}}, .x = 4, .y = 4, .flag = 0});

  const std::vector<Sign> signs{textSign({.x = 4, .y = 4, .width = 40, .height = 20})};
  const SignResources resources{
      .text = [](std::string_view) { return std::string{"OPEN"}; },
      .font = [](std::string_view) { return &boldFont(); },
  };
  CHECK(paintSigns(images, signs, resources).patches.size() == 1);
  const PaintedSigns painted = paintSigns(images, signs, resources, &objects);
  REQUIRE(painted.patches.size() == 2);
  CHECK(painted.patches.back().kind == SignTarget::Kind::Page);

  MapImages patched = images;
  applySignPatches(patched, painted.patches, objects.sprites);
  CHECK(countOf(patched.background, 1) > 0);
  for (std::int32_t y = 0; y < 20; ++y) {
    for (std::int32_t x = 0; x < 40; ++x) {
      const std::uint8_t texel = pixel(patched.pages.front().image, TexX + x, TexY + y);
      if (x == 20 && y == 10) {
        CHECK(texel == 3);
      } else {
        CHECK(texel == pixel(patched.background, 4 + x, 4 + y));
      }
    }
  }
}

TEST_CASE("a sprite cut a few pixels off its instance still gets the sign where it came from") {
  MapImages images;
  // A background of scattered greys, so only one shift lines the sprite up with it.
  images.background = filled(64, 32, 0);
  for (std::size_t index = 0; index < images.background.indices.size(); ++index) {
    images.background.indices[index] =
        static_cast<std::uint8_t>(4 + (((index * 2654435761U) >> 7U) % 16));
  }
  images.backgroundPalettes = {testPalette()};
  dwe::assets::MapTexturePage page{
      .bitsPerPixel = 8,
      .vramX = dwe::assets::MapVramLayout::FirstPageX,
      .vramY = 0,
      .clutRow = 0,
      .image = filled(256, 256, 0),
      .cluts = {},
  };
  // The texels came from the background two pixels right of where the instance draws them.
  for (std::int32_t y = 0; y < 20; ++y) {
    for (std::int32_t x = 0; x < 40; ++x) {
      page.image.indices[(static_cast<std::size_t>(y) * 256) + static_cast<std::size_t>(x)] =
          pixel(images.background, 6 + x, 4 + y);
    }
  }
  images.pages.push_back(page);
  dwe::assets::MapObjects objects;
  objects.sprites.push_back({.texX = 0,
                             .texY = 0,
                             .width = 40,
                             .height = 20,
                             .position = {},
                             .clut = -1,
                             .transparency = 0});
  objects.instances.push_back({.frames = {{.sprite = 0, .time = 0}}, .x = 4, .y = 4, .flag = 0});

  Sign sign = textSign({.x = 8, .y = 6, .width = 30, .height = 14});
  sign.clear.mode = SignClear::Mode::Fill;
  sign.clear.color = PaletteColor{.red = 0, .green = 0, .blue = 0, .alpha = 255};
  const SignResources resources{
      .text = [](std::string_view) { return std::string{"OPEN"}; },
      .font = [](std::string_view) { return &boldFont(); },
  };
  const PaintedSigns painted = paintSigns(images, std::vector<Sign>{sign}, resources, &objects);
  REQUIRE(painted.patches.size() == 2);
  MapImages patched = images;
  applySignPatches(patched, painted.patches, objects.sprites);
  for (std::int32_t y = 0; y < 20; ++y) {
    for (std::int32_t x = 0; x < 40; ++x) {
      CHECK(pixel(patched.pages.front().image, x, y) == pixel(patched.background, 6 + x, 4 + y));
    }
  }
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

TEST_CASE("map signs read the packs' overlays per language and keep the painting") {
  dwe::assets::MemoryFileSystem memory;
  memory.addFile("game/pack.yaml", "id: game\nversion: 1.0.0\nlayer: base\n");
  memory.addFile("game/ui/fonts/noto_sans_bold.ttf", fontFile("noto_sans_bold"));
  memory.addFile("game/signs/test01.yaml",
                 "signs:\n  - {id: neon, region: [0, 0, 32, 16], text: signs.neon, clear: none}\n");
  memory.addFile("game/signs/es/test01.yaml",
                 "signs:\n  - {id: mat, region: [0, 16, 32, 16], text: signs.mat, clear: none}\n");
  auto files =
      dwe::assets::VirtualFileSystem::mount(memory, std::vector<std::filesystem::path>{"game"});
  REQUIRE_MESSAGE(files.has_value(), files.error().message);

  MapSigns signs{*files};
  CHECK(signs.overlay("test01", "en").signs.size() == 1);
  CHECK(signs.overlay("test01", "es").signs.size() == 2);
  CHECK(signs.overlay("other", "es").signs.empty());

  MapImages images;
  images.background = filled(32, 32, 0);
  images.backgroundPalettes = {testPalette()};
  int asked = 0;
  std::string language = "en";
  const auto text = [&](std::string_view key) {
    ++asked;
    if (key == "signs.neon") {
      return std::string{language == "es" ? "COLISEO" : "ARENA"};
    }
    return std::string{"BIENVENIDO"};
  };
  const PaintedSigns& english = signs.painted(images, nullptr, "test01", "en", 0, text);
  CHECK(english.patches.size() == 1);
  CHECK(asked == 1);
  signs.painted(images, nullptr, "test01", "en", 0, text);
  CHECK(asked == 1);

  language = "es";
  const PaintedSigns& spanish = signs.painted(images, nullptr, "test01", "es", 0, text);
  CHECK(spanish.patches.size() == 2);
  CHECK(asked == 3);
  // New texts of the same language (another revision) paint again.
  signs.painted(images, nullptr, "test01", "es", 1, text);
  CHECK(asked == 5);
}
