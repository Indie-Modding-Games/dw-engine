#pragma once

#include <CoreMath.hpp>

#include <optional>

namespace dwe::render {

// The screen the original frames a map for, in pixels (main.c: GsInitGraph(320, 240)): a viewport
// with this aspect ratio shows exactly what it showed.
inline constexpr glm::vec2 OriginalScreenSize{320.0F, 240.0F};

// The fixed camera of a field map, in world space (docs/architecture/world-space.md).
struct MapCameraDesc {
  glm::vec3 eye{0.0F};
  glm::vec3 target{0.0F, 0.0F, -1.0F};
  // The original's projection distance H: background pixels per unit of x / z in view space.
  float focalLength = 1.0F;
  // The size of the whole prerendered background, in pixels.
  glm::vec2 backgroundSize = OriginalScreenSize;
};

// A point projected by a map camera: where it falls on the background and how far it is from the
// camera.
struct BackgroundPoint {
  glm::vec2 pixel{0.0F};
  float viewDepth = 0.0F;
};

// The fixed viewpoint of a field map's camera: where it stands and looks, and how world points
// project onto the prerendered background, whatever part of it a viewport shows.
class MapViewpoint {
public:
  explicit MapViewpoint(const MapCameraDesc& desc);

  [[nodiscard]] const MapCameraDesc& desc() const { return desc_; }

  // World to view (right-handed, looking down -Z).
  [[nodiscard]] const glm::mat4& view() const { return view_; }

  // Distance from the camera along its axis (the original's SZ) of a world point.
  [[nodiscard]] float viewDepth(glm::vec3 world) const;

  // The background pixel a world point projects to, as the original computes it; nothing for points
  // behind the camera.
  [[nodiscard]] std::optional<BackgroundPoint> projectToBackground(glm::vec3 world) const;

  // The projection of the flat ground, y = 0: (x, z, 1) times it is the background pixel and 1,
  // both multiplied by the view depth.
  [[nodiscard]] glm::mat3 groundToBackground() const;

  // The world point seen at a background pixel on the horizontal plane y = groundHeight; nothing
  // when that ray does not meet the plane in front of the camera.
  [[nodiscard]] std::optional<glm::vec3> groundAt(glm::vec2 pixel, float groundHeight) const;

private:
  MapCameraDesc desc_;
  glm::mat4 view_{1.0F};
  glm::mat4 inverseView_{1.0F};
};

} // namespace dwe::render
