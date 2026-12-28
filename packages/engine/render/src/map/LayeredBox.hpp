#pragma once

#include <CoreMath.hpp>
#include <MapLayerInstances.hpp>
#include <MapSwitches.hpp>
#include <MapTie.hpp>
#include <RenderDrawer.hpp>

#include <map/MapLayeredPlanes.hpp>
#include <map/MapLayeredPush.hpp>

#include <cstddef>
#include <optional>
#include <span>
#include <vector>

namespace dwe::render {

// A rectangle of a map's background, in its pixels.
struct LayeredBox {
  glm::vec2 first{0.0F};
  glm::vec2 last{0.0F};
};

// What the water of a map is drawn into: the regions, the mix of hours, how long it has moved, and
// how strong the moon is on it.
struct LayeredView {
  DrawContext& context;
  std::span<const LayeredRegion> regions;
  const LayeredPush& hours;
  double seconds = 0.0;
  float moon = 0.0F;
};

// A number from 0 to 1 for what is at this place: no two waters of a map go in step.
[[nodiscard]] float numberOf(glm::vec2 position);

// The part of a region that is in a box.
[[nodiscard]] std::optional<LayeredRegion> partOf(const LayeredRegion& region,
                                                  const LayeredBox& box);

// The boxes of what a map draws over its ground, seen as what each goes with says.
class TiedBoxes {
public:
  void add(const LayeredBox& box, const assets::MapTie& tie);
  void clear() {
    boxes_.clear();
    entries_.clear();
  }
  void follow(const MapLayerInstances& objects, const MapSwitches& switches);

  // All of them: the ground has to be drawn again under what is no longer seen, too.
  [[nodiscard]] std::span<const LayeredBox> all() const { return boxes_; }
  // Calls `draw` with the number of each box that is seen and each part of the regions in it.
  template <typename Draw>
  void eachPart(std::span<const LayeredRegion> regions, Draw&& draw) const {
    for (std::size_t box = 0; box < boxes_.size(); ++box) {
      for (const LayeredRegion& region : regions) {
        if (const auto part = entries_[box].shown ? partOf(region, boxes_[box]) : std::nullopt) {
          draw(box, *part);
        }
      }
    }
  }

private:
  struct Entry {
    assets::MapTie tie;
    bool shown = true;
  };

  std::vector<LayeredBox> boxes_;
  std::vector<Entry> entries_;
};

// Adds the parts of the regions that are in the boxes.
void addParts(std::span<const LayeredRegion> regions, std::span<const LayeredBox> boxes,
              std::vector<LayeredRegion>& parts);

// Adds two triangles over a region; `vertexAt` gives the vertex of a background pixel from it and
// its place in clip space.
template <typename Vertex, typename VertexAt>
void addRegion(std::vector<Vertex>& vertices, const LayeredRegion& region, VertexAt&& vertexAt) {
  const auto corner = [&](float right, float bottom) {
    const glm::vec2 at{right, bottom};
    return vertexAt(glm::mix(region.pixelMin, region.pixelMax, at),
                    glm::mix(region.clipMin, region.clipMax, at));
  };
  const Vertex topRight = corner(1.0F, 0.0F);
  const Vertex bottomLeft = corner(0.0F, 1.0F);
  vertices.insert(vertices.end(), {corner(0.0F, 0.0F), bottomLeft, topRight, topRight, bottomLeft,
                                   corner(1.0F, 1.0F)});
}

} // namespace dwe::render
