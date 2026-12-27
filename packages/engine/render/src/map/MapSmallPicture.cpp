#include "map/MapSmallPicture.hpp"

#include <RenderMapScene.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <functional>

namespace dwe::render {
namespace {

constexpr float Shrink = 2.0F;
constexpr std::size_t Channels = 4;
constexpr auto Day = static_cast<std::size_t>(TimeOfDay::Day);

using Colour = std::array<std::uint32_t, 3>;

// The texels one small one stands for along a side.
struct Reach {
  std::uint32_t from = 0;
  std::uint32_t to = 0;
};

Reach reachOf(std::uint32_t at, std::uint32_t side, std::uint32_t smallSide) {
  const auto start = [&](std::uint32_t place) {
    return static_cast<std::uint32_t>(std::uint64_t{place} * side / smallSide);
  };
  return {.from = start(at), .to = std::max(start(at) + 1, start(at + 1))};
}

// The mean colour of a block of texels, each one read by `texel`.
template <typename Texel>
Colour meanOf(Reach columns, Reach rows, std::uint32_t width, Texel texel) {
  Colour sum{};
  for (std::uint32_t y = rows.from; y < rows.to; ++y) {
    for (std::uint32_t x = columns.from; x < columns.to; ++x) {
      const Colour read = texel((std::size_t{y} * width) + x);
      std::ranges::transform(sum, read, sum.begin(), std::plus{});
    }
  }
  const std::uint32_t texels = (rows.to - rows.from) * (columns.to - columns.from);
  std::ranges::transform(sum, sum.begin(), [&](std::uint32_t channel) { return channel / texels; });
  return sum;
}

// Shrinks a picture of `width` x `height` texels, each one read by `texel`, to the small size.
template <typename Texel>
assets::Image shrunk(std::uint32_t width, std::uint32_t height, glm::vec2 mapSize, Texel texel) {
  const auto sideOf = [](float side) {
    return static_cast<std::uint32_t>(std::max(1.0F, std::round(side / Shrink)));
  };
  assets::Image small{.width = sideOf(mapSize.x), .height = sideOf(mapSize.y), .pixels = {}};
  small.pixels.reserve(std::size_t{small.width} * small.height * Channels);
  for (std::uint32_t row = 0; row < small.height; ++row) {
    const Reach rows = reachOf(row, height, small.height);
    for (std::uint32_t column = 0; column < small.width; ++column) {
      const Colour mean = meanOf(reachOf(column, width, small.width), rows, width, texel);
      for (const std::uint32_t channel : mean) {
        small.pixels.push_back(static_cast<std::byte>(channel));
      }
      small.pixels.push_back(std::byte{0xFF});
    }
  }
  return small;
}

assets::Image shrunk(const assets::Image& picture, glm::vec2 mapSize) {
  return shrunk(picture.width, picture.height, mapSize, [&](std::size_t at) {
    const std::byte* texel = &picture.pixels[at * Channels];
    return Colour{std::to_integer<std::uint32_t>(texel[0]),
                  std::to_integer<std::uint32_t>(texel[1]),
                  std::to_integer<std::uint32_t>(texel[2])};
  });
}

} // namespace

assets::Image smallPictureOf(const MapSceneData& scene) {
  const glm::vec2 mapSize = scene.camera.backgroundSize;
  if (scene.layers) {
    if (const auto& day = scene.layers->layers.hours.at(Day)) {
      if (const assets::Image* picture = scene.layers->find(day->picture)) {
        return shrunk(*picture, mapSize);
      }
    }
  }
  if (scene.images.replacement && !scene.images.replacement->variants.empty()) {
    return shrunk(scene.images.replacement->variants.front(), mapSize);
  }
  const assets::IndexedImage& background = scene.images.background;
  if (background.indices.empty() || scene.images.backgroundPalettes.empty()) {
    return {};
  }
  const auto& palette = scene.images.backgroundPalettes.front();
  return shrunk(background.width, background.height, mapSize, [&](std::size_t at) {
    const std::size_t index = background.indices[at];
    const assets::PaletteColor colour =
        index < palette.size() ? palette[index] : assets::PaletteColor{};
    return Colour{colour.red, colour.green, colour.blue};
  });
}

} // namespace dwe::render
