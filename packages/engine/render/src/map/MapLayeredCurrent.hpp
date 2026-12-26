#pragma once

#include <MapLayerImages.hpp>
#include <MapLayeredTextures.hpp>
#include <RhiPipeline.hpp>

#include <map/LayeredBox.hpp>
#include <map/MapLayeredFlows.hpp>

#include <optional>
#include <span>
#include <vector>

namespace dwe::render {

// The part of a map where its current is seen, or nothing when it is nowhere.
[[nodiscard]] std::optional<LayeredBox> boxOfCurrent(const assets::Image& picture,
                                                     glm::vec2 mapSize);

// The ground of a map in layers that flows with its own painting (map_current.slang), drawn over
// itself every frame.
class MapLayeredCurrent {
public:
  void load(const assets::MapLayerImages& images, const MapLayeredTextures& textures);
  void release() { box_.reset(); }
  [[nodiscard]] bool loaded() const { return box_.has_value(); }
  // Where it is.
  [[nodiscard]] std::span<const LayeredBox> boxes() const;
  // Draws it in the regions; false when there was no room for it.
  bool draw(const LayeredView& view, const rhi::GraphicsPipeline& pipeline);

private:
  std::optional<LayeredBox> box_;
  // The same at every corner.
  FlowVertex every_;
  std::vector<FlowVertex> vertices_;
  glm::vec2 mapSize_{1.0F};
};

} // namespace dwe::render
