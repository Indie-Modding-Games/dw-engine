#pragma once

namespace dwe::render {

// What the player lets a map in layers do.
struct MapLayersLook {
  // Its pieces, lamps and planes move; off, everything rests where it was painted.
  bool living = true;
  // Its planes slide by their own share when the camera moves; off, all go with the ground.
  bool cameraDepth = true;
  // Its ground moves too: water, falls, lava, grit, flames and far clouds. Off, they rest where
  // they are and the ground is drawn once, which is what a slow machine needs.
  bool flow = true;

  bool operator==(const MapLayersLook&) const = default;
};

} // namespace dwe::render
