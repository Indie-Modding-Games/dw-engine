#include <MapLayerImages.hpp>

#include <map/MapLayerHalving.hpp>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <map>
#include <string>

namespace dwe::assets {

namespace {

constexpr float HalvedDensity = 2.0F;

// How many pixels of a picture go in a background pixel, by name: the fewest of its uses.
class Densities {
public:
  void add(const MapHourNames& names, float density) {
    for (const std::string& name : names) {
      add(name, density);
    }
  }
  void add(const std::string& name, float density) {
    const auto [known, isNew] = fewest_.emplace(name, density);
    known->second = std::min(known->second, density);
  }
  [[nodiscard]] float of(const std::string& name, float unknown) const {
    const auto known = fewest_.find(name);
    return known == fewest_.end() ? unknown : known->second;
  }

private:
  std::map<std::string, float, std::less<>> fewest_;
};

Densities densitiesOf(const MapLayerImages& images) {
  Densities densities;
  const auto ground = static_cast<float>(images.scale);
  for (const MapPiece& piece : images.layers.pieces) {
    densities.add(piece.picture, piece.scale.value_or(ground));
  }
  for (const auto* planes : {&images.layers.far, &images.layers.front}) {
    for (const MapPlane& plane : *planes) {
      const Image& picture = *images.find(plane.picture[DayHour]);
      densities.add(plane.picture, static_cast<float>(picture.width) / images.sizeOf(plane).x);
    }
  }
  return densities;
}

// Light has no edges to lose.
bool isLight(const MapLayers& layers, std::string_view name) {
  return std::ranges::any_of(layers.lights,
                             [name](const MapLampLight& lamps) { return lamps.picture == name; }) ||
         std::ranges::any_of(layers.hours,
                             [name](const auto& hour) { return hour && hour->relight == name; });
}

// The mean of each four pixels, whose colours come multiplied by their alpha.
Image halved(const Image& image) {
  constexpr std::size_t PixelBytes = 4;
  Image half{.width = image.width / 2, .height = image.height / 2, .pixels = {}};
  half.pixels.resize(std::size_t{half.width} * half.height * PixelBytes);
  const std::size_t row = std::size_t{image.width} * PixelBytes;
  std::size_t into = 0;
  for (std::size_t y = 0; y < half.height; ++y) {
    for (std::size_t x = 0; x < half.width; ++x) {
      const std::size_t first = (y * 2 * row) + (x * 2 * PixelBytes);
      for (std::size_t at = first; at < first + PixelBytes; ++at) {
        const auto sum = std::to_integer<std::uint32_t>(image.pixels[at]) +
                         std::to_integer<std::uint32_t>(image.pixels[at + PixelBytes]) +
                         std::to_integer<std::uint32_t>(image.pixels[at + row]) +
                         std::to_integer<std::uint32_t>(image.pixels[at + row + PixelBytes]);
        half.pixels[into++] = static_cast<std::byte>((sum + 2) / 4);
      }
    }
  }
  return half;
}

} // namespace

bool holdsNumbers(const MapLayers& layers, std::string_view name) {
  return (layers.cover && layers.cover->picture == name) ||
         (layers.water && layers.water->shore == name) ||
         (layers.flows && layers.flows->mask == name) || layers.current == name;
}

void halvePictures(MapLayerImages& images) {
  const Densities densities = densitiesOf(images);
  for (auto& [name, image] : images.pictures) {
    const float overTheMap = static_cast<float>(image.width) / images.mapSize.x;
    const bool fine =
        isLight(images.layers, name) || densities.of(name, overTheMap) >= HalvedDensity;
    if (fine && !holdsNumbers(images.layers, name) && image.width % 2 == 0 &&
        image.height % 2 == 0) {
      image = halved(image);
      images.halved.insert(name);
    }
  }
}

} // namespace dwe::assets
