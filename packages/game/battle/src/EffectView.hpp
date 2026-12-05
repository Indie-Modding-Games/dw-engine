#pragma once

#include <EffectGeometry.hpp>

#include <cstdint>

namespace dwe::game::battle {

// What the battle's camera shows, for the effects that draw on the screen or face the camera.
struct EffectView {
  // How much of the screen the battle shows, in the original's pixels (at least its 320 x 240):
  // a tiled screen layer (render_scrolling_background) repeats its tiles out to these edges, which
  // a wider window shows past the original's.
  EffectScreenPoint screen = OriginalScreen;
  // The camera's world-to-view transform in the console's axes (GsWSMATRIX: 4096 is 1, t in world
  // units).
  EffectMatrix camera;
  // The projection distance H (GsSetProjection): pixels per unit of x and y over the view depth.
  std::int32_t projection = DefaultProjection;
  // Where the projection's centre falls (the original's drawing offset), in pixels from the
  // screen's centre: what the effects place by their projection moves with it.
  EffectScreenPoint centre;

  // BTL_setupFixedCamera's projection distance.
  static constexpr std::int32_t DefaultProjection = 0x200;

  bool operator==(const EffectView&) const = default;
};

} // namespace dwe::game::battle
