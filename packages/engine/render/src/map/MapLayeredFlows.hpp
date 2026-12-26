#pragma once

#include <CoreMath.hpp>
#include <MapLayerImages.hpp>
#include <MapLayeredTextures.hpp>
#include <RhiPipeline.hpp>

#include <map/LayeredBox.hpp>

#include <span>
#include <vector>

namespace dwe::render {

// One vertex of map_flow.slang.
struct FlowVertex {
  // Clip space, and where on the map, 0 to 1.
  glm::vec4 place{0.0F};
  // How many rims from the middle of the rim, and how many from there the eye is.
  glm::vec4 at{0.0F};
  // Its own seconds, a number of its own, and the size of a background pixel on the map.
  glm::vec4 now{0.0F};
  // The ground of each hour and the picture of the flows; the noise and the lace.
  glm::u16vec4 pictures{0};
  glm::u16vec4 made{0};
};
std::span<const rhi::VertexAttribute> flowAttributes();

// The whirls of a map in layers, drawn over its still water every frame.
class MapLayeredFlows {
public:
  void load(const assets::MapLayerImages& images, const MapLayeredTextures& textures);
  void release();
  // Where they are.
  [[nodiscard]] TiedBoxes& boxes() { return boxes_; }
  [[nodiscard]] const TiedBoxes& boxes() const { return boxes_; }
  // Draws them in the regions; false when there was no room for them.
  bool draw(const LayeredView& view, const rhi::GraphicsPipeline& pipeline);

private:
  struct Whirl {
    assets::MapFlow flow;
    // The same at every corner.
    FlowVertex every;
  };

  void add(const Whirl& whirl, const LayeredRegion& part, double seconds);

  std::vector<Whirl> whirls_;
  TiedBoxes boxes_;
  std::vector<FlowVertex> vertices_;
  glm::vec2 mapSize_{1.0F};
};

} // namespace dwe::render
