#pragma once

#include <CoreMath.hpp>
#include <MapLayerImages.hpp>
#include <MapLayeredTextures.hpp>

#include <map/MapLayeredQuads.hpp>

#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

namespace dwe::render {

// A rectangle of what is drawn into, in clip space, and the background pixels seen there.
struct LayeredRegion {
  glm::vec2 clipMin{0.0F};
  glm::vec2 clipMax{0.0F};
  glm::vec2 pixelMin{0.0F};
  glm::vec2 pixelMax{0.0F};
};

// What the planes are seen with: the background pixel they centre on, which is the middle of the
// map for them to go with the ground, the mix of hours, and how long they have moved.
struct PlaneView {
  glm::vec2 centre{0.0F};
  assets::PerHour<float> hours{};
  double seconds = 0.0;
};

// The planes of a map in layers on one side of its characters: each hangs centred over the map and
// slides its own share of what the ground does.
class MapLayeredPlanes {
public:
  void load(std::span<const assets::MapPlane> planes, const MapLayeredTextures& textures,
            const assets::MapLayerImages& images);
  void release() { planes_.clear(); }
  [[nodiscard]] std::size_t size() const { return planes_.size(); }

  // Whether some plane drifts or breathes, so that it changes with the camera still.
  [[nodiscard]] bool moving() const;

  // Adds a plane's part of a region.
  void add(MapLayeredQuads& quads, std::size_t plane, const LayeredRegion& region,
           const PlaneView& view, glm::vec2 tint = glm::vec2{1.0F}, std::uint32_t flags = 0) const;

private:
  struct Plane {
    assets::MapPlane plane;
    glm::uvec4 pictures{0};
    glm::vec2 size{1.0F};
  };

  std::vector<Plane> planes_;
  glm::vec2 mapSize_{1.0F};
};

} // namespace dwe::render
