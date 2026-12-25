#include <ActionMap.hpp>
#include <UiGlyphArt.hpp>
#include <UiHostServices.hpp>
#include <UiPrompts.hpp>

#include <doctest/doctest.h>

#include <array>
#include <cstddef>
#include <cstdint>
#include <format>
#include <string>
#include <string_view>

#include "GameTexts.hpp"

namespace dwe::ui {
namespace {

using fixture::GameTexts;
using platform::GamepadFamily;

constexpr std::array Families{GamepadFamily::Xbox, GamepadFamily::PlayStation,
                              GamepadFamily::Nintendo, GamepadFamily::Steam,
                              GamepadFamily::Generic};
constexpr std::uint32_t ClassicHeight = 12;
constexpr std::uint32_t ClassicButtonWidth = 16;
constexpr std::uint32_t ModernSide = 64;

// Loads an image through the host's files, checks that image_size agrees, and gives its size.
ImageSize sizeOf(const PackFiles& files, const std::string& reference) {
  CAPTURE(reference);
  const auto image = files.loadImage(reference);
  REQUIRE(image.has_value());
  CHECK(image->pixels.width == image->size.width);
  CHECK(image->pixels.height == image->size.height);
  CHECK(image->pixels.pixels.size() ==
        std::size_t{image->size.width} * image->size.height * BytesPerRgbaPixel);
  const auto size = files.imageSize(reference);
  REQUIRE(size.has_value());
  CHECK(size->width == image->size.width);
  CHECK(size->height == image->size.height);
  return image->size;
}

std::string padSymbol(const GameTexts& texts, GamepadFamily family, std::size_t button) {
  input::ActionMap map;
  map.bind("confirm", input::GamepadButtonBinding{static_cast<platform::GamepadButton>(button)});
  return promptGlyph(map, input::DeviceKind::Gamepad, family, "confirm", *texts.catalog).symbol;
}

} // namespace

TEST_CASE("the host gives a backend the drawing of a glyph by its reference") {
  const GameTexts texts{"en"};
  const PackFiles files{*texts.files, EngineCodeRules{}};

  const ImageSize button = sizeOf(files, "glyph/classic/button/A/0");
  CHECK(button.width == ClassicButtonWidth);
  CHECK(button.height == ClassicHeight);
  const ImageSize cap = sizeOf(files, "glyph/classic/cap/OPTIONS/1");
  CHECK(cap.width == static_cast<std::uint32_t>(classicCapWidth("OPTIONS")));
  CHECK(cap.height == ClassicHeight);
  const ImageSize modern = sizeOf(files, "glyph/modern/@cross");
  CHECK(modern.width == ModernSide);
  CHECK(modern.height == ModernSide);
}

TEST_CASE("the host draws every button of every pad family") {
  const GameTexts texts{"en"};
  const PackFiles files{*texts.files, EngineCodeRules{}};
  for (const GamepadFamily family : Families) {
    CAPTURE(gamepadFamilyName(family));
    for (std::size_t button = 0; button < platform::GamepadButtonCount; ++button) {
      const std::string symbol = padSymbol(texts, family, button);
      CHECK(sizeOf(files, std::format("glyph/classic/button/{}/0", symbol)).height ==
            ClassicHeight);
      CHECK(sizeOf(files, std::format("glyph/classic/cap/{}/0", symbol)).width ==
            static_cast<std::uint32_t>(classicCapWidth(symbol)));
      if (symbol.starts_with('@') && !symbol.starts_with("@dpad_")) {
        CHECK(sizeOf(files, std::format("glyph/modern/{}", symbol)).width == ModernSide);
      }
    }
  }
}

TEST_CASE("a glyph or an image the host does not have is an error") {
  const GameTexts texts{"en"};
  const PackFiles files{*texts.files, EngineCodeRules{}};
  for (const std::string_view reference :
       {"glyph/modern/@star", "glyph/classic/button/A/3", "glyph/", "game:ui/no_such_image"}) {
    CAPTURE(reference);
    CHECK_FALSE(files.loadImage(reference).has_value());
    CHECK_FALSE(files.imageSize(reference).has_value());
  }
}

} // namespace dwe::ui
