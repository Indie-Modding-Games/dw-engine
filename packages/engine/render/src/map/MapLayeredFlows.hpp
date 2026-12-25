#pragma once

#include <CoreMath.hpp>
#include <MapLayeredTextures.hpp>
#include <MapLayers.hpp>
#include <RenderDrawer.hpp>
#include <RhiPipeline.hpp>

#include <map/MapLayeredPlanes.hpp>
#include <map/MapLayeredPush.hpp>

#include <cstdint>
#include <optional>
#include <span>
#include <vector>

namespace dwe::render {

// One vertex of map_flow.slang.
struct FlowVertex {
  // Clip space, and where on the map, 0 to 1.
  glm::vec4 place{0.0F};
  // Where on its picture; for a whirl, how many rims from the middle of the rim.
  glm::vec2 at{0.0F};
  glm::vec2 eye{0.0F};
  // How much of a turn it has gone, and 1 for a whirl.
  glm::vec2 turned{0.0F};
  glm::uvec4 pictures{0};
};
std::span<const rhi::VertexAttribute> flowAttributes();

// How much of its picture a flow has gone along, 0 to 1.
[[nodiscard]] float flowed(const assets::MapFlow& flow, double seconds);

// The part of a region a flow lies on.
[[nodiscard]] std::optional<LayeredRegion> flowPart(const LayeredRegion& region,
                                                    const assets::MapFlow& flow);

// The painted falls and whirls of a map in layers, drawn over its ground every frame.
class MapLayeredFlows {
public:
  void load(const assets::MapLayers& layers, const MapLayeredTextures& textures, glm::vec2 mapSize);
  void release() { flows_.clear(); }
  [[nodiscard]] bool loaded() const { return !flows_.empty(); }

  // The parts of the regions a flow lies on: their ground has to be drawn again under it.
  [[nodiscard]] std::vector<LayeredRegion> under(std::span<const LayeredRegion> regions) const;
  // Draws them in the regions; false when there was no room for them.
  bool draw(DrawContext& context, std::span<const LayeredRegion> regions,
            const rhi::GraphicsPipeline& pipeline, const LayeredPush& hours, double seconds);

private:
  struct Flow {
    assets::MapFlow flow;
    glm::uvec4 pictures{0};
  };

  void add(const Flow& entry, const LayeredRegion& part, float gone);

  std::vector<Flow> flows_;
  std::vector<FlowVertex> vertices_;
  glm::vec2 mapSize_{1.0F};
};

} // namespace dwe::render
