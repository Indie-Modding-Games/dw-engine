#pragma once

#include <CoreMath.hpp>
#include <MapCamera.hpp>
#include <MapLayerImages.hpp>
#include <MapLayeredTextures.hpp>
#include <MapWaterShore.hpp>
#include <RenderDrawer.hpp>
#include <RhiPipeline.hpp>
#include <WaveArrivals.hpp>

#include <map/LayeredBox.hpp>
#include <map/WaterEye.hpp>
#include <map/WaterWaves.hpp>

#include <array>
#include <optional>
#include <span>
#include <vector>

namespace dwe::render {

// One vertex of map_water.slang.
struct WaterVertex {
  // All that a square can have near: one left out would end at the square's edge.
  static constexpr std::size_t Fronts = 8;
  static constexpr std::size_t Rings = 2;

  // Clip space, and where on the map, 0 to 1.
  glm::vec4 place{0.0F};
  // The way from the eye, and how high it is over the water.
  glm::vec4 ray{0.0F};
  // The way up the land, and where the eye is.
  glm::vec4 landAndEye{0.0F};
  // The picture of each hour and the noise; the bed of each and the lace; the shore, the kind and
  // how strong the moon is.
  glm::u16vec4 ground{0};
  glm::u16vec4 bed{0};
  glm::u16vec4 shore{0};
  // Seconds, units along the shore, and where the light lies.
  glm::vec4 now{0.0F};
  glm::vec4 white{0.0F};
  glm::vec4 sky{0.0F};
  // Seconds since each was due, and the rest of it (packedFront).
  std::array<glm::vec2, Fronts> fronts{};
  std::array<glm::vec4, Rings> rings{};
  glm::vec4 stands{0.0F};
};
std::span<const rhi::VertexAttribute> waterAttributes();

// The living water of a map in layers, drawn into the ground's target every frame.
class MapLayeredWater {
public:
  // `waves` outlives it, and takes those of the map shown.
  explicit MapLayeredWater(WaveArrivals& waves) : waves_(&waves) {}

  void load(const assets::MapLayerImages& images, const MapWaterShore& shore,
            const MapLayeredTextures& textures, const MapCamera& camera);
  void release();
  [[nodiscard]] bool loaded() const { return water_.has_value(); }
  // Moves its waves on, in the map's seconds; `player` is a background pixel.
  void update(double before, double now, glm::vec2 player);

  // Draws the squares seen in the regions; false when there was no room for them.
  bool draw(const LayeredView& view, const rhi::GraphicsPipeline& pipeline);

private:
  [[nodiscard]] WaterVertex common(const LayeredView& view) const;
  void addWaves(WaterVertex& vertex, const WaterSquareRange& square, double seconds) const;
  void addSquare(const LayeredRegion& region, const WaterSquareRange& square, WaterVertex vertex);
  [[nodiscard]] glm::vec2 landward(glm::vec2 pixel) const;

  std::optional<assets::MapWater> water_;
  MapWaterShore shore_;
  WaveArrivals* waves_;
  WaterVertex still_;
  WaterEye eye_;
  glm::vec2 mapSize_{1.0F};
  // Units a second.
  glm::vec2 flow_{0.0F};
  // Where the light's path lies, and the background pixel the moon is seen at.
  glm::vec2 glint_{0.0F};
  std::optional<glm::vec2> moon_;
  std::vector<WaterFront> fronts_;
  std::vector<WaterRing> rings_;
  std::vector<WaterVertex> vertices_;
};

} // namespace dwe::render
