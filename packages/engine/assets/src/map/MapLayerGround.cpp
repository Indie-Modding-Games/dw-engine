#include <MapHours.hpp>
#include <MapImages.hpp>
#include <MapLayerImages.hpp>

#include <map/MapLayerGround.hpp>

#include <algorithm>
#include <cstddef>
#include <format>
#include <string>
#include <utility>

namespace dwe::assets {

namespace {

constexpr std::size_t PixelBytes = 4;

// The background of a variant as it is seen: nothing lies behind it, so all of it is drawn.
Image wholeBackground(const MapImages& images, std::size_t variant) {
  Image image;
  if (images.replacement) {
    image = images.replacement->variants[variant];
  } else {
    image.width = images.background.width;
    image.height = images.background.height;
    image.pixels.reserve(images.background.indices.size() * PixelBytes);
    for (const std::uint8_t index : images.background.indices) {
      const PaletteColor color = images.backgroundPalettes[variant][index];
      for (const std::uint8_t channel : {color.red, color.green, color.blue, color.alpha}) {
        image.pixels.push_back(std::byte{channel});
      }
    }
  }
  for (std::size_t alpha = PixelBytes - 1; alpha < image.pixels.size(); alpha += PixelBytes) {
    image.pixels[alpha] = std::byte{0xFF};
  }
  return image;
}

} // namespace

void takeGround(MapLayerImages& layers, const MapImages& images) {
  for (std::size_t hour = 0; hour < MapHours.size(); ++hour) {
    const auto named = std::ranges::find(images.backgroundVariants, MapHours[hour]);
    // A map with one background is drawn with it at every hour, whatever its name.
    if (named == images.backgroundVariants.end() && hour != 0) {
      continue;
    }
    const std::size_t variant =
        named == images.backgroundVariants.end()
            ? 0
            : static_cast<std::size_t>(named - images.backgroundVariants.begin());
    // Not a name a layers.yaml may use, so it is none of its pictures.
    std::string name = std::format("background_{}.png", MapHours[hour]);
    layers.layers.hours[hour] = MapHourPicture{.picture = name};
    layers.pictures.emplace_back(std::move(name), wholeBackground(images, variant));
  }
}

} // namespace dwe::assets
