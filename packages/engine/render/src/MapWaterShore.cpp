#include <MapWaterShore.hpp>

#include <map/WaterNoise.hpp>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <functional>
#include <limits>
#include <utility>

namespace dwe::render {

namespace {

constexpr std::size_t ShorePixelBytes = 4;
// The range the shader reads: units up the land from ShoreLow, and of the climb or the depth.
constexpr float ShoreLow = -(assets::ShoreRange + assets::ShoreLowest);
constexpr float ShoreHigh = -assets::ShoreLowest;
constexpr float OtherHigh = assets::ShoreClimb;
// How soft the waves end at a calm stretch, in background pixels.
constexpr float CalmEdge = 12.0F;
// Where the open water starts, and one place in how many of it is kept.
constexpr float OpenWater = -1.2F;
constexpr std::size_t OpenStep = 97;
// How far up the land any wave of a kind can be seen.
constexpr float SeaLand = 5.6F;
constexpr float LakeLand = 1.1F;

struct Field {
  int width;
  int height;
  std::vector<float> values;

  [[nodiscard]] float at(int x, int y) const {
    const int column = std::clamp(x, 0, width - 1);
    const int row = std::clamp(y, 0, height - 1);
    return values[(static_cast<std::size_t>(row) * static_cast<std::size_t>(width)) +
                  static_cast<std::size_t>(column)];
  }
};

// The mean over 2 * radius + 1 pixels along `step`.
Field averaged(const Field& field, int radius, glm::ivec2 step) {
  Field out{.width = field.width, .height = field.height, .values = field.values};
  const float share = 1.0F / static_cast<float>((2 * radius) + 1);
  const int lines = step.x != 0 ? field.height : field.width;
  const int length = step.x != 0 ? field.width : field.height;
  for (int line = 0; line < lines; ++line) {
    const glm::ivec2 start = step.x != 0 ? glm::ivec2{0, line} : glm::ivec2{line, 0};
    const auto value = [&](int along) {
      return field.at(start.x + (step.x * along), start.y + (step.y * along));
    };
    float sum = 0.0F;
    for (int along = -radius; along <= radius; ++along) {
      sum += value(along);
    }
    for (int along = 0; along < length; ++along) {
      const glm::ivec2 pixel = start + (step * along);
      out.values[static_cast<std::size_t>((pixel.y * field.width) + pixel.x)] = sum * share;
      sum += value(along + radius + 1) - value(along - radius);
    }
  }
  return out;
}

Field smoothed(Field field, int radius) {
  for (int round = 0; round < 2; ++round) {
    field = averaged(averaged(field, radius, {1, 0}), radius, {0, 1});
  }
  return field;
}

// Smoothed among the pixels the water can reach: the picture says nothing of the others, a rock's
// or a pier's, and they would leave a ring round them. Those keep a value of their own only far
// from it.
Field smoothedWhereOpen(const Field& field, const Field& open, int radius) {
  constexpr float LeastShare = 0.01F;
  Field known = field;
  std::ranges::transform(field.values, open.values, known.values.begin(), std::multiplies{});
  known = smoothed(std::move(known), radius);
  const Field share = smoothed(open, radius);
  for (std::size_t at = 0; at < known.values.size(); ++at) {
    known.values[at] =
        share.values[at] > LeastShare ? known.values[at] / share.values[at] : field.values[at];
  }
  return known;
}

template <typename Value>
Field fieldOf(const assets::Image& picture, Value value) {
  Field field{.width = static_cast<int>(picture.width),
              .height = static_cast<int>(picture.height),
              .values = {}};
  field.values.reserve(picture.pixels.size() / ShorePixelBytes);
  for (std::size_t at = 0; at < picture.pixels.size(); at += ShorePixelBytes) {
    const auto channel = [&](std::size_t index) {
      return static_cast<float>(std::to_integer<int>(picture.pixels[at + index])) / 255.0F;
    };
    field.values.push_back(value(channel));
  }
  return field;
}

// A value from 0 to 1 in two bytes, the high one first.
void put(std::vector<std::byte>& bytes, std::size_t at, float value) {
  const auto whole =
      static_cast<std::uint32_t>(std::lround(std::clamp(value, 0.0F, 1.0F) * 65535.0F));
  bytes[at] = static_cast<std::byte>(whole >> 8U);
  bytes[at + 1] = static_cast<std::byte>(whole & 0xFFU);
}

float calmAt(const assets::MapWater& water, glm::vec2 pixel) {
  float waves = 1.0F;
  for (const assets::MapWaterCalm& calm : water.calm) {
    const glm::vec2 outside =
        glm::max(glm::max(calm.first - pixel, pixel - calm.last), glm::vec2{0.0F});
    waves = std::min(waves, glm::smoothstep(0.0F, CalmEdge, glm::length(outside)));
  }
  return waves;
}

struct Fields {
  Field up;
  Field open;
  float pixelsPerTexel;
};

// The squares that hold water that is seen, or land it may reach.
std::vector<WaterSquareRange> squaresOf(const assets::MapWater& water, const Fields& fields) {
  const int side = std::max(1, static_cast<int>(WaterSquare / fields.pixelsPerTexel));
  const float reached = water.kind == assets::MapWaterKind::Sea ? SeaLand : LakeLand;
  std::vector<WaterSquareRange> squares;
  for (int row = 0; row < fields.up.height; row += side) {
    for (int column = 0; column < fields.up.width; column += side) {
      WaterSquareRange square{.first = glm::vec2{column, row} * fields.pixelsPerTexel,
                              .low = std::numeric_limits<float>::max(),
                              .high = std::numeric_limits<float>::lowest()};
      float open = 0.0F;
      for (int index = 0; index < (side + 1) * (side + 1); ++index) {
        const glm::ivec2 texel{column + (index % (side + 1)), row + (index / (side + 1))};
        square.low = std::min(square.low, fields.up.at(texel.x, texel.y));
        square.high = std::max(square.high, fields.up.at(texel.x, texel.y));
        open = std::max(open, fields.open.at(texel.x, texel.y));
      }
      if (open > 0.0F && square.low < reached) {
        squares.push_back(square);
      }
    }
  }
  return squares;
}

} // namespace

MapWaterShore MapWaterShore::from(const assets::MapWater& water, const assets::Image& picture,
                                  glm::vec2 mapSize) {
  const float pixelsPerTexel = mapSize.x / static_cast<float>(picture.width);
  Field open = fieldOf(picture, [](auto channel) { return channel(3); });
  // Units up the land from here on: a wave climbs.
  Field up =
      smoothedWhereOpen(fieldOf(picture,
                                [](auto channel) {
                                  return -((channel(0) * assets::ShoreRange) + assets::ShoreLowest);
                                }),
                        open, 1);
  const Field other = smoothedWhereOpen(
      fieldOf(picture,
              [](auto channel) {
                const bool wet = (channel(0) * assets::ShoreRange) + assets::ShoreLowest > 0.0F;
                return channel(1) * (wet ? assets::ShoreDepth : assets::ShoreClimb);
              }),
      open, 1);
  const Field along =
      smoothedWhereOpen(fieldOf(picture, [](auto channel) { return channel(2); }), open, 6);
  const Fields fields{
      .up = std::move(up), .open = std::move(open), .pixelsPerTexel = pixelsPerTexel};
  MapWaterShore shore{.width = picture.width, .height = picture.height};
  shore.distances.resize(picture.pixels.size());
  shore.places.resize(picture.pixels.size());
  for (std::size_t texel = 0; texel < other.values.size(); ++texel) {
    const std::size_t at = texel * ShorePixelBytes;
    const float up = fields.up.values[texel];
    const glm::vec2 pixel =
        (glm::vec2{texel % picture.width, texel / picture.width} + 0.5F) * pixelsPerTexel;
    put(shore.distances, at, (up - ShoreLow) / (ShoreHigh - ShoreLow));
    put(shore.distances, at + 2, other.values[texel] / OtherHigh);
    put(shore.places, at, along.values[texel]);
    shore.places[at + 2] = picture.pixels[at + 3];
    shore.places[at + 3] = static_cast<std::byte>(std::lround(calmAt(water, pixel) * 255.0F));
    if (texel % OpenStep == 0 && up < OpenWater && fields.open.values[texel] >= 1.0F) {
      shore.open.push_back(pixel);
    }
  }
  shore.squares = squaresOf(water, fields);
  for (const WaterSquareRange& square : shore.squares) {
    const glm::vec2 middle = square.first + (WaterSquare * 0.5F);
    if (square.low <= 0.0F && square.high >= 0.0F && calmAt(water, middle) > 0.5F) {
      shore.line.push_back(middle);
    }
  }
  const Field broad = smoothedWhereOpen(fields.up, fields.open, 10);
  shore.corners = glm::ivec2{glm::ceil(mapSize / WaterSquare)} + 1;
  for (int corner = 0; corner < shore.corners.x * shore.corners.y; ++corner) {
    const glm::ivec2 texel{glm::vec2{corner % shore.corners.x, corner / shore.corners.x} *
                           WaterSquare / pixelsPerTexel};
    constexpr int Reach = 6;
    shore.land.emplace_back(broad.at(texel.x + Reach, texel.y) - broad.at(texel.x - Reach, texel.y),
                            broad.at(texel.x, texel.y + Reach) -
                                broad.at(texel.x, texel.y - Reach));
  }
  return shore;
}

namespace {

void addPicture(assets::MapLayerImages& images, std::string_view name, std::uint32_t width,
                std::uint32_t height, std::vector<std::byte> pixels) {
  images.pictures.emplace_back(
      name, assets::Image{.width = width, .height = height, .pixels = std::move(pixels)});
}

} // namespace

void MapWaterShore::addNoise(assets::MapLayerImages& images) {
  addPicture(images, Noise, WaterNoiseSize, WaterNoiseSize,
             {waterNoise().begin(), waterNoise().end()});
  addPicture(images, Lace, WaterNoiseSize, WaterNoiseSize,
             {waterLace().begin(), waterLace().end()});
}

MapWaterShore MapWaterShore::takenFrom(assets::MapLayerImages& images) {
  const assets::MapWater& water = *images.layers.water;
  MapWaterShore shore = from(water, *images.find(water.shore), images.mapSize);
  std::erase_if(images.pictures, [&](const auto& picture) { return picture.first == water.shore; });
  addPicture(images, Distances, shore.width, shore.height, std::exchange(shore.distances, {}));
  addPicture(images, Places, shore.width, shore.height, std::exchange(shore.places, {}));
  return shore;
}

glm::vec2 MapWaterShore::landAt(glm::vec2 pixel) const {
  const glm::ivec2 corner =
      glm::clamp(glm::ivec2{glm::round(pixel / WaterSquare)}, glm::ivec2{0}, corners - 1);
  return land[static_cast<std::size_t>((corner.y * corners.x) + corner.x)];
}

} // namespace dwe::render
