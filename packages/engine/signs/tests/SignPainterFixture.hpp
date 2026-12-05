#pragma once

#include <IndexedImage.hpp>
#include <SignFont.hpp>
#include <SignOverlay.hpp>

#include <doctest/doctest.h>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <format>
#include <fstream>
#include <iterator>
#include <limits>
#include <string_view>
#include <utility>
#include <vector>

// The pictures, palette, font and signs the sign painter's tests draw with.
namespace dwe::signs::testing {

using assets::IndexedImage;
using assets::PaletteColor;

inline std::vector<std::byte> fileBytes(const std::filesystem::path& path) {
  std::ifstream stream{path, std::ios::binary};
  REQUIRE_MESSAGE(stream.good(), path.string());
  const std::vector<char> bytes{std::istreambuf_iterator<char>{stream}, {}};
  std::vector<std::byte> file(bytes.size());
  std::ranges::transform(bytes, file.begin(), [](char c) { return static_cast<std::byte>(c); });
  return file;
}

inline std::vector<std::byte> fontFile(std::string_view name) {
  return fileBytes(std::filesystem::path{DWE_GAME_PACK} / "ui" / "fonts" /
                   std::format("{}.{}", name, name.starts_with("cjk/") ? "otf" : "ttf"));
}

inline const SignFont& boldFont() {
  static const SignFont font = [] {
    auto loaded = SignFont::load(fontFile("noto_sans_bold"));
    REQUIRE_MESSAGE(loaded.has_value(), loaded.error().message);
    return std::move(*loaded);
  }();
  return font;
}

// Black 0, white 1, red 2, green 3, then a ramp of greys 4..19 (16 steps), and a transparent 20.
inline std::vector<PaletteColor> testPalette() {
  std::vector<PaletteColor> palette{
      {.red = 0, .green = 0, .blue = 0, .alpha = 255},
      {.red = 255, .green = 255, .blue = 255, .alpha = 255},
      {.red = 255, .green = 0, .blue = 0, .alpha = 255},
      {.red = 0, .green = 255, .blue = 0, .alpha = 255},
  };
  for (int step = 0; step < 16; ++step) {
    const auto grey = static_cast<std::uint8_t>(step * 17);
    palette.push_back({.red = grey, .green = grey, .blue = grey, .alpha = 255});
  }
  palette.push_back({.red = 9, .green = 9, .blue = 9, .alpha = 0});
  return palette;
}

inline IndexedImage filled(std::uint32_t width, std::uint32_t height, std::uint8_t index) {
  return {.width = width,
          .height = height,
          .indices = std::vector<std::uint8_t>(static_cast<std::size_t>(width) * height, index),
          .palette = {}};
}

inline std::uint8_t pixel(const IndexedImage& image, std::int32_t x, std::int32_t y) {
  return image.indices[(static_cast<std::size_t>(y) * image.width) + static_cast<std::size_t>(x)];
}

inline std::size_t countOf(const IndexedImage& image, std::uint8_t index) {
  return static_cast<std::size_t>(std::ranges::count(image.indices, index));
}

// The bounding box of the pixels with an index.
inline PixelRect inkOf(const IndexedImage& image, std::uint8_t index) {
  std::int32_t left = std::numeric_limits<std::int32_t>::max();
  std::int32_t top = std::numeric_limits<std::int32_t>::max();
  std::int32_t right = -1;
  std::int32_t bottom = -1;
  for (std::size_t at = 0; at < image.indices.size(); ++at) {
    if (image.indices[at] != index) {
      continue;
    }
    const auto x = static_cast<std::int32_t>(at % image.width);
    const auto y = static_cast<std::int32_t>(at / image.width);
    left = std::min(left, x);
    top = std::min(top, y);
    right = std::max(right, x + 1);
    bottom = std::max(bottom, y + 1);
  }
  if (right < 0) {
    return PixelRect{};
  }
  return {.x = left, .y = top, .width = right - left, .height = bottom - top};
}

inline PixelRect paintedOf(const IndexedImage& image, std::uint8_t background) {
  IndexedImage marked = image;
  std::ranges::transform(marked.indices, marked.indices.begin(),
                         [&](std::uint8_t index) { return index == background ? 0 : 1; });
  return inkOf(marked, 1);
}

inline Sign textSign(PixelRect region) {
  Sign sign;
  sign.id = "test";
  sign.region = region;
  sign.clear.mode = SignClear::Mode::None;
  sign.size = 12.0F;
  sign.style.color = {.red = 255, .green = 255, .blue = 255, .alpha = 255};
  return sign;
}

} // namespace dwe::signs::testing
