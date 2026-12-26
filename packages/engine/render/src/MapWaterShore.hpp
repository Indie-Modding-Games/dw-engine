#pragma once

#include <AssetsImage.hpp>
#include <CoreMath.hpp>
#include <MapLayerImages.hpp>
#include <MapWater.hpp>

#include <cstddef>
#include <string_view>
#include <vector>

namespace dwe::render {

// The side of a square of water, in background pixels: what no water touches is not drawn.
inline constexpr float WaterSquare = 32.0F;

// A square of the map with water, or land the water reaches.
struct WaterSquareRange {
  glm::vec2 first{0.0F};
  // Units up the land, the lowest and the highest.
  float low = 0.0F;
  float high = 0.0F;
};

// A map's shore picture as the water is drawn from it. Its eight bits are smoothed, so that no line
// of the water steps, and kept in sixteen (map_water.slang reads them). It takes long to make: a
// map is read with it, off the main thread.
struct MapWaterShore {
  std::uint32_t width = 0;
  std::uint32_t height = 0;
  // Distance and climb or depth, two channels each; along, two channels, water seen (its lower
  // half) and foam (its upper half), and waves.
  std::vector<std::byte> distances{};
  std::vector<std::byte> places{};
  std::vector<WaterSquareRange> squares{};
  // The way up the land at the corners of the squares, in background pixels, row by row.
  glm::ivec2 corners{0};
  std::vector<glm::vec2> land{};
  // Open water where a ring may be born, in background pixels.
  std::vector<glm::vec2> open{};
  // Background pixels on the shore line where waves come in, one a square.
  std::vector<glm::vec2> line{};

  // The names its textures have among a map's pictures; no file of a pack has a blank in its name.
  static constexpr std::string_view Distances = "water distances";
  static constexpr std::string_view Places = "water places";
  static constexpr std::string_view Noise = "water noise";
  static constexpr std::string_view Lace = "water lace";

  // The shore of a map with water; its textures take the shore picture's place in `images`.
  static MapWaterShore takenFrom(assets::MapLayerImages& images);
  // Adds what all the water that moves is made from.
  static void addNoise(assets::MapLayerImages& images);
  static MapWaterShore from(const assets::MapWater& water, const assets::Image& picture,
                            glm::vec2 mapSize);
  [[nodiscard]] glm::vec2 landAt(glm::vec2 pixel) const;
};

} // namespace dwe::render
