#include <UiWorldMap.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <utility>
#include <vector>

namespace dwe::ui {
namespace {

// How far the land reaches past an area's radius, as a multiple of it.
constexpr float LandReach = 1.75F;
// The sharpness of the smooth union of the areas' land: higher joins them with tighter necks.
constexpr float UnionSharpness = 9.0F;
// How much the noise moves the coast (in units of reach) and the borders (in canvas units).
constexpr float CoastWobble = 0.24F;
constexpr float BorderWarp = 15.0F;
// The size of the noise's features, in canvas units.
constexpr float CoastScale = 42.0F;
constexpr float WarpScale = 70.0F;
constexpr float GrainScale = 9.0F;

struct Rgb {
  float r = 0.0F;
  float g = 0.0F;
  float b = 0.0F;
};

Rgb rgbOf(std::uint32_t rgba) {
  constexpr float Max = 255.0F;
  constexpr std::uint32_t Byte = 0xFF;
  return {.r = static_cast<float>((rgba >> 24U) & Byte) / Max,
          .g = static_cast<float>((rgba >> 16U) & Byte) / Max,
          .b = static_cast<float>((rgba >> 8U) & Byte) / Max};
}

Rgb mix(Rgb a, Rgb b, float t) {
  return {.r = a.r + ((b.r - a.r) * t), .g = a.g + ((b.g - a.g) * t), .b = a.b + ((b.b - a.b) * t)};
}

Rgb scale(Rgb c, float f) {
  return {.r = c.r * f, .g = c.g * f, .b = c.b * f};
}

void put(assets::Image& image, std::size_t index, Rgb c) {
  constexpr float Max = 255.0F;
  const auto byteOf = [](float v) {
    return static_cast<std::byte>(std::lround(std::clamp(v, 0.0F, 1.0F) * Max));
  };
  const std::size_t offset = index * 4;
  image.pixels[offset] = byteOf(c.r);
  image.pixels[offset + 1] = byteOf(c.g);
  image.pixels[offset + 2] = byteOf(c.b);
  image.pixels[offset + 3] = std::byte{0xFF};
}

Rgb get(const assets::Image& image, std::size_t index) {
  constexpr float Max = 255.0F;
  const std::size_t offset = index * 4;
  return {.r = static_cast<float>(image.pixels[offset]) / Max,
          .g = static_cast<float>(image.pixels[offset + 1]) / Max,
          .b = static_cast<float>(image.pixels[offset + 2]) / Max};
}

float smoothstep(float edge0, float edge1, float x) {
  const float t = std::clamp((x - edge0) / (edge1 - edge0), 0.0F, 1.0F);
  return t * t * (3.0F - (2.0F * t));
}

// A hash of a lattice point to [0, 1).
float hash(std::int32_t x, std::int32_t y, std::uint32_t seed) {
  std::uint32_t h = (static_cast<std::uint32_t>(x) * 374761393U) +
                    (static_cast<std::uint32_t>(y) * 668265263U) + (seed * 2246822519U);
  h = (h ^ (h >> 13U)) * 1274126177U;
  h ^= h >> 16U;
  constexpr float Range = 16777216.0F;
  return static_cast<float>(h & 0xFFFFFFU) / Range;
}

// Smooth value noise in [0, 1).
float valueNoise(float x, float y, std::uint32_t seed) {
  const float fx = std::floor(x);
  const float fy = std::floor(y);
  const auto ix = static_cast<std::int32_t>(fx);
  const auto iy = static_cast<std::int32_t>(fy);
  const float tx = smoothstep(0.0F, 1.0F, x - fx);
  const float ty = smoothstep(0.0F, 1.0F, y - fy);
  const float top = hash(ix, iy, seed) + ((hash(ix + 1, iy, seed) - hash(ix, iy, seed)) * tx);
  const float bottom =
      hash(ix, iy + 1, seed) + ((hash(ix + 1, iy + 1, seed) - hash(ix, iy + 1, seed)) * tx);
  return top + ((bottom - top) * ty);
}

// Three octaves of value noise, centred on 0 (about -0.5 to 0.5).
float fractalNoise(float x, float y, std::uint32_t seed) {
  float sum = 0.0F;
  float amplitude = 0.5F;
  float frequency = 1.0F;
  float total = 0.0F;
  for (std::uint32_t octave = 0; octave < 3; ++octave) {
    sum += amplitude * valueNoise(x * frequency, y * frequency, seed + octave);
    total += amplitude;
    amplitude *= 0.5F;
    frequency *= 2.0F;
  }
  return (sum / total) - 0.5F;
}

// How far into the land a point lies: above 0 on land, below 0 at sea, about 1 at an area's centre.
float landAt(const WorldMapPicture& picture, float x, float y, std::uint32_t seed) {
  float sum = 0.0F;
  for (const WorldMapArea& area : picture.areas) {
    const float reach = std::max(area.radius, 1.0F) * LandReach;
    const float distance = std::hypot(x - area.x, y - area.y);
    sum += std::exp(UnionSharpness * (1.0F - (distance / reach)));
  }
  if (sum <= 0.0F) {
    return -1.0F;
  }
  const float land = std::log(sum) / UnionSharpness;
  return land + (CoastWobble * fractalNoise(x / CoastScale, y / CoastScale, seed));
}

std::size_t nearestArea(const WorldMapPicture& picture, float x, float y, std::uint32_t seed) {
  const float wx = x + (BorderWarp * fractalNoise(x / WarpScale, y / WarpScale, seed + 11U));
  const float wy = y + (BorderWarp * fractalNoise(x / WarpScale, y / WarpScale, seed + 23U));
  std::size_t best = 0;
  float bestScore = std::numeric_limits<float>::max();
  for (std::size_t i = 0; i < picture.areas.size(); ++i) {
    const WorldMapArea& area = picture.areas[i];
    const float score = std::hypot(wx - area.x, wy - area.y) / std::max(area.radius, 1.0F);
    if (score < bestScore) {
      bestScore = score;
      best = i;
    }
  }
  return best;
}

// A dab of road ink centred on (cx, cy): the pixels on land within `width` of it.
void dabRoad(assets::Image& image, const std::vector<std::int32_t>& regions, float cx, float cy,
             float width, Rgb colour) {
  const auto half = static_cast<std::int32_t>(std::ceil(width));
  for (std::int32_t dy = -half; dy <= half; ++dy) {
    for (std::int32_t dx = -half; dx <= half; ++dx) {
      const auto px = static_cast<std::int32_t>(cx) + dx;
      const auto py = static_cast<std::int32_t>(cy) + dy;
      if (px < 0 || py < 0 || std::cmp_greater_equal(px, image.width) ||
          std::cmp_greater_equal(py, image.height) ||
          std::hypot(static_cast<float>(px) + 0.5F - cx, static_cast<float>(py) + 0.5F - cy) >
              width) {
        continue;
      }
      const std::size_t index =
          (static_cast<std::size_t>(py) * image.width) + static_cast<std::size_t>(px);
      if (regions[index] >= 0) {
        put(image, index, mix(get(image, index), colour, 0.7F));
      }
    }
  }
}

void drawRoad(assets::Image& image, const std::vector<std::int32_t>& regions, float x0, float y0,
              float x1, float y1, float width, Rgb colour) {
  const float length = std::hypot(x1 - x0, y1 - y0);
  if (length < 1.0F) {
    return;
  }
  // Dashes of 10 pixels with gaps of 7, in steps of half a pixel.
  constexpr float Dash = 10.0F;
  constexpr float Period = 17.0F;
  const auto steps = static_cast<std::int32_t>(length * 2.0F);
  for (std::int32_t step = 0; step <= steps; ++step) {
    const float along = static_cast<float>(step) * 0.5F;
    if (std::fmod(along, Period) < Dash) {
      const float t = along / length;
      dabRoad(image, regions, x0 + ((x1 - x0) * t), y0 + ((y1 - y0) * t), width, colour);
    }
  }
}

// The land under every pixel of the image and the area it belongs to, -1 for the sea.
struct Survey {
  std::uint32_t width = 0;
  std::uint32_t height = 0;
  std::vector<float> land;
  std::vector<std::int32_t> regions;

  // The area at a pixel, -1 off the image.
  [[nodiscard]] std::int32_t regionAt(std::int64_t px, std::int64_t py) const {
    if (px < 0 || py < 0 || px >= width || py >= height) {
      return -1;
    }
    return regions[(static_cast<std::size_t>(py) * width) + static_cast<std::size_t>(px)];
  }
};

// A pixel of the image: where it is, its index and its centre in world units.
struct Pixel {
  std::uint32_t px = 0;
  std::uint32_t py = 0;
  std::size_t index = 0;
  float x = 0.0F;
  float y = 0.0F;
};

Pixel pixelAt(std::uint32_t px, std::uint32_t py, std::uint32_t width, float unitsPerPixel) {
  return {.px = px,
          .py = py,
          .index = (static_cast<std::size_t>(py) * width) + px,
          .x = (static_cast<float>(px) + 0.5F) * unitsPerPixel,
          .y = (static_cast<float>(py) + 0.5F) * unitsPerPixel};
}

// Calls visit with every pixel of the image, row by row.
template <typename Visit>
void forEachPixel(const assets::Image& image, float unitsPerPixel, Visit visit) {
  for (std::uint32_t py = 0; py < image.height; ++py) {
    for (std::uint32_t px = 0; px < image.width; ++px) {
      visit(pixelAt(px, py, image.width, unitsPerPixel));
    }
  }
}

Survey survey(const WorldMapPicture& picture, const assets::Image& image, float unitsPerPixel,
              std::uint32_t seed) {
  const std::size_t count = static_cast<std::size_t>(image.width) * image.height;
  Survey found{.width = image.width,
               .height = image.height,
               .land = std::vector<float>(count),
               .regions = std::vector<std::int32_t>(count, -1)};
  forEachPixel(image, unitsPerPixel, [&](const Pixel& pixel) {
    found.land[pixel.index] = landAt(picture, pixel.x, pixel.y, seed);
    if (found.land[pixel.index] > 0.0F) {
      found.regions[pixel.index] =
          static_cast<std::int32_t>(nearestArea(picture, pixel.x, pixel.y, seed));
    }
  });
  return found;
}

// The colours of the sea, the coast, the borders and every area (faded when it is not known).
struct Palette {
  Rgb deep;
  Rgb shallow;
  Rgb coast;
  Rgb border;
  std::vector<Rgb> areas;
};

Palette paletteOf(const WorldMapPicture& picture, const WorldMapStyle& style) {
  Palette palette{.deep = rgbOf(style.deepSea),
                  .shallow = rgbOf(style.shallowSea),
                  .coast = rgbOf(style.coast),
                  .border = rgbOf(style.border),
                  .areas = {}};
  const Rgb unknown = rgbOf(style.unknown);
  palette.areas.reserve(picture.areas.size());
  for (const WorldMapArea& area : picture.areas) {
    const Rgb colour = rgbOf(area.colour);
    palette.areas.push_back(area.known ? colour : mix(colour, unknown, style.unknownFade));
  }
  return palette;
}

// Whether land meets sea within `reach` pixels of a pixel: the coast's ink.
bool nearCoast(const Survey& found, const Pixel& pixel, std::int32_t reach) {
  const bool sea = found.regions[pixel.index] < 0;
  for (std::int32_t dy = -reach; dy <= reach; ++dy) {
    for (std::int32_t dx = -reach; dx <= reach; ++dx) {
      if ((found.regionAt(std::int64_t{pixel.px} + dx, std::int64_t{pixel.py} + dy) < 0) != sea) {
        return true;
      }
    }
  }
  return false;
}

// The shallows fade into the deep sea away from the coast, with faint ripples.
Rgb seaColour(const Survey& found, const Pixel& pixel, const Palette& palette, std::uint32_t seed) {
  const float depth = smoothstep(0.0F, 0.45F, -found.land[pixel.index]);
  const Rgb colour = mix(palette.shallow, palette.deep, depth);
  const float ripple = std::sin((pixel.y / 6.0F) +
                                (9.0F * fractalNoise(pixel.x / 40.0F, pixel.y / 40.0F, seed + 5U)));
  return ripple > 0.96F && depth > 0.35F ? mix(colour, palette.shallow, 0.2F) : colour;
}

// An area's colour with its grain and relief, and a dotted border where it meets another area.
Rgb landColour(const Survey& found, const Pixel& pixel, const Palette& palette,
               std::uint32_t seed) {
  const std::int32_t region = found.regions[pixel.index];
  const float grain = fractalNoise(pixel.x / GrainScale, pixel.y / GrainScale, seed + 31U);
  const float relief = fractalNoise(pixel.x / 30.0F, pixel.y / 30.0F, seed + 41U);
  const Rgb colour = scale(palette.areas[static_cast<std::size_t>(region)],
                           0.94F + (0.10F * grain) + (0.12F * relief));
  const bool edge = found.regionAt(std::int64_t{pixel.px} + 1, pixel.py) != region ||
                    found.regionAt(pixel.px, std::int64_t{pixel.py} + 1) != region;
  const bool dot = ((pixel.px + pixel.py) / 3U) % 2U == 0U;
  return edge && dot ? palette.border : colour;
}

// A parchment vignette towards the edges.
Rgb vignette(Rgb colour, const Pixel& pixel, const assets::Image& image) {
  const float u = (static_cast<float>(pixel.px) / static_cast<float>(image.width)) - 0.5F;
  const float v = (static_cast<float>(pixel.py) / static_cast<float>(image.height)) - 0.5F;
  const float edgeness = std::max(std::abs(u), std::abs(v)) * 2.0F;
  return scale(colour, 1.0F - (0.22F * smoothstep(0.7F, 1.0F, edgeness)));
}

void paintPixels(assets::Image& image, const Survey& found, const Palette& palette,
                 const WorldMapStyle& style, float unitsPerPixel) {
  // The coast's ink is about two pixels wide whatever the image's size.
  const auto coastReach =
      static_cast<std::int32_t>(std::max(1.0F, static_cast<float>(style.pixelsWide) / 700.0F));
  forEachPixel(image, unitsPerPixel, [&](const Pixel& pixel) {
    Rgb colour = found.regions[pixel.index] < 0 ? seaColour(found, pixel, palette, style.seed)
                                                : landColour(found, pixel, palette, style.seed);
    if (nearCoast(found, pixel, coastReach)) {
      colour = palette.coast;
    }
    put(image, pixel.index, vignette(colour, pixel, image));
  });
}

void drawRoads(assets::Image& image, const WorldMapPicture& picture, const WorldMapStyle& style,
               const Survey& found, float unitsPerPixel) {
  const Rgb road = rgbOf(style.road);
  const Rgb unknown = rgbOf(style.unknown);
  const float roadWidth = std::max(1.0F, static_cast<float>(style.pixelsWide) / 650.0F);
  for (const WorldMapRoad& link : picture.roads) {
    if (link.from >= picture.areas.size() || link.to >= picture.areas.size()) {
      continue;
    }
    const WorldMapArea& from = picture.areas[link.from];
    const WorldMapArea& to = picture.areas[link.to];
    const Rgb colour = from.known && to.known ? road : mix(road, unknown, 0.5F);
    drawRoad(image, found.regions, from.x / unitsPerPixel, from.y / unitsPerPixel,
             to.x / unitsPerPixel, to.y / unitsPerPixel, roadWidth, colour);
  }
}

} // namespace

std::optional<std::size_t> worldMapAreaAt(const WorldMapPicture& picture, float x, float y,
                                          std::uint32_t seed) {
  if (picture.areas.empty() || landAt(picture, x, y, seed) <= 0.0F) {
    return std::nullopt;
  }
  return nearestArea(picture, x, y, seed);
}

assets::Image paintWorldMap(const WorldMapPicture& picture, const WorldMapStyle& style) {
  assets::Image image;
  if (picture.areas.empty() || picture.width <= 0.0F || picture.height <= 0.0F ||
      style.pixelsWide == 0) {
    return image;
  }
  const float unitsPerPixel = picture.width / static_cast<float>(style.pixelsWide);
  image.width = style.pixelsWide;
  image.height = std::max<std::uint32_t>(
      1, static_cast<std::uint32_t>(std::lround(picture.height / unitsPerPixel)));
  image.pixels.resize(static_cast<std::size_t>(image.width) * image.height * 4);
  // First the land and the area of every pixel, then the colours, which look at the neighbours.
  const Survey found = survey(picture, image, unitsPerPixel, style.seed);
  paintPixels(image, found, paletteOf(picture, style), style, unitsPerPixel);
  drawRoads(image, picture, style, found, unitsPerPixel);
  return image;
}

WorldMapPoint locateOnWorldMap(const WorldMapPicture& picture, float x, float y) {
  if (picture.width <= 0.0F || picture.height <= 0.0F) {
    return {};
  }
  return {.u = std::clamp(x / picture.width, 0.0F, 1.0F),
          .v = std::clamp(y / picture.height, 0.0F, 1.0F)};
}

} // namespace dwe::ui
