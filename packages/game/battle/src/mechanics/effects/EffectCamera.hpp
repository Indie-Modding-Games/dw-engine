#pragma once

#include <EffectGeometry.hpp>
#include <EffectView.hpp>

#include <cstdint>
#include <utility>

namespace dwe::game::battle {

// A world point on the screen (worldPosToScreenPos): its pixel from the projection's centre, its
// view depth (SZ) and the GTE's error flag (bit 31: a step of the transform saturated).
struct EffectProjection {
  EffectScreenPoint pixel;
  std::int32_t depth = 0;
  bool fault = false;
};

// The camera the effects project with: the battle's (setView) or, after setup_fixed_camera, the
// effects' fixed one (battle_effect.c: BTL_setupFixedCamera until BTL_restoreCameraView or the
// next frame; main.c: gameLoop sets the map's view again every frame).
class EffectCamera {
public:
  void setView(const EffectView& view) { view_ = view; }
  [[nodiscard]] const EffectView& view() const { return view_; }
  void setFixed(bool fixed) { fixed_ = fixed; }
  // The projection distance in use (GsSetProjection).
  [[nodiscard]] std::int32_t distance() const;
  // GsWSMATRIX.
  [[nodiscard]] EffectMatrix worldToScreen() const;
  [[nodiscard]] EffectProjection projection(const EffectVector& world) const;
  [[nodiscard]] std::pair<EffectScreenPoint, std::int32_t> project(const EffectVector& world) const;

private:
  EffectView view_;
  bool fixed_ = false;
};

} // namespace dwe::game::battle
