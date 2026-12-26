#pragma once

#include <CoreMath.hpp>
#include <MapCamera.hpp>
#include <MapGrit.hpp>
#include <MapLayerImages.hpp>
#include <RenderDrawer.hpp>
#include <RhiPipeline.hpp>

#include <map/MapLayeredPoints.hpp>
#include <map/MapLayeredPush.hpp>
#include <map/MapLayeredQuads.hpp>

#include <vector>

namespace dwe::render {

// Adds what a crack lets go after `seconds`, the same for everybody at the same time: a thin
// curtain of sand or two or three stones, and nothing for 10 to 25 seconds after.
void addGrit(std::vector<LayeredPoint>& points, const assets::MapGrit& grit, double seconds);

// The view depth just before the wall that grit falls along, from the cover of the map; MapFarClip
// when there is none.
float wallDepth(const assets::MapGrit& grit, const assets::MapCover& cover,
                const assets::Image& image, glm::vec2 mapSize);

// The sand and stones of a map in layers, with the colour of the ground they come from. A
// character nearer than where they land is in front of them.
class MapLayeredGrit {
public:
  void load(const assets::MapLayerImages& images, const MapCamera& camera);
  void release() { cracks_.clear(); }
  void draw(DrawContext& context, const MapCamera& camera, const rhi::GraphicsPipeline& pipeline,
            const LayeredPush& push, double seconds, float shade);

private:
  struct Crack {
    assets::MapGrit grit;
    assets::PerHour<glm::vec3> colours{};
    float depth = 0.0F;
  };

  std::vector<Crack> cracks_;
  std::vector<LayeredPoint> points_;
  MapLayeredQuads quads_;
  glm::vec2 mapSize_{1.0F};
};

} // namespace dwe::render
