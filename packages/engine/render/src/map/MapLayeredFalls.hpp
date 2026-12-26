#pragma once

#include <CoreMath.hpp>
#include <MapFallFoot.hpp>
#include <MapLayerImages.hpp>
#include <MapLayerInstances.hpp>
#include <MapLayeredTextures.hpp>
#include <RhiPipeline.hpp>

#include <map/LayeredBox.hpp>
#include <map/WaterEye.hpp>

#include <cstddef>
#include <span>
#include <vector>

namespace dwe::render {

// One vertex of map_fall.slang.
struct FallVertex {
  // Clip space, and where on the map, 0 to 1.
  glm::vec4 place{0.0F};
  // Background pixels from the corner of the fall's box, and the box's size.
  glm::vec4 at{0.0F};
  // The way from the eye, in units, and how far down the water is.
  glm::vec4 ray{0.0F};
  // The eye, and how far the current goes in a second.
  glm::vec4 eyeAndCurrent{0.0F};
  // The middle of the foot on the water, and from there to its right end.
  glm::vec4 foot{0.0F};
  // The ends of the foot from the corner of the box, in background pixels: left and right.
  glm::vec4 line{0.0F};
  // Seconds, pictures it falls in one, background pixels a picture is long, and its own number.
  glm::vec4 now{0.0F};
  // Its picture of each hour and that of the flows; noise, lace, water seen, and 1 for the foot.
  glm::u16vec4 pictures{0};
  glm::u16vec4 made{0};
};
std::span<const rhi::VertexAttribute> fallAttributes();

// The painted falls of a map in layers and the water they churn where they land, drawn over its
// ground every frame.
class MapLayeredFalls {
public:
  void load(const assets::MapLayerImages& images, const MapLayeredTextures& textures,
            const MapCamera& camera);
  void release();
  // Draws them in the regions; false when there was no room for them.
  bool draw(const LayeredView& view, const rhi::GraphicsPipeline& pipeline);
  // Where they are, and where they churn.
  [[nodiscard]] TiedBoxes& boxes() { return boxes_; }
  [[nodiscard]] const TiedBoxes& boxes() const { return boxes_; }

private:
  // The water that falls and the water it churns are two boxes with the same vertex.
  static constexpr std::size_t BoxesOfOne = 2;

  void add(std::size_t box, const LayeredRegion& part, float seconds);

  // What each has the same at every corner.
  std::vector<FallVertex> falls_;
  TiedBoxes boxes_;
  std::vector<FallVertex> vertices_;
  WaterEye eye_;
  glm::vec2 mapSize_{1.0F};
};

} // namespace dwe::render
