#pragma once

#include <dwe/game/evolution/rules.hpp>

#include <glm/glm.hpp>

#include <cstdint>

#include "evolution/scene/EvolutionSceneState.hpp"

namespace dwe::app {

struct FieldStage;

// Where the camera circling the partner stands and looks.
struct EvolutionOrbit {
  glm::vec3 eye{0.0F};
  glm::vec3 target{0.0F};
};

// The map camera when the scenery went (EVL_D_800688E8, DRAWING_OFFSET, VIEWPORT_DISTANCE).
struct EvolutionMapView {
  glm::vec3 eye{0.0F};
  glm::vec3 target{0.0F};
  glm::mat4 projection{1.0F};
  float focalLength = 1.0F;
};

// The evolution's camera (GS_VIEWPOINT, evl.c: EVL_updateEvoCamera): where it stands and looks,
// its projection distance, how far the picture drops and how far it has moved from the map's
// off-centre projection to a centred one (DRAWING_OFFSET to 160, 120), from 0 to 1.
class EvolutionCamera {
public:
  // The map's camera as the scenery goes: the scene's camera starts there.
  void captureMap(const FieldFeature& scene);
  // EVL_updateEvoCamera (evl.c:702) while closing: aim at the partner, move in, then circle it.
  void close(const EvolutionRun& run, EvolutionSize size, const FieldFeature& scene);
  // Turns round the partner by `step` and stands on the orbit.
  void turn(std::int32_t step, const EvolutionRun& run, EvolutionSize size,
            const FieldFeature& scene);
  // Puts the camera on the stage.
  void show(FieldStage& stage, const FieldFeature& scene) const;
  [[nodiscard]] float focalLength() const { return focalLength_; }

private:
  // EVL_calculateCameraVectors: the camera circling the partner at the current angle.
  [[nodiscard]] EvolutionOrbit orbitAt(const game::evolution::EvolutionSceneCamera& rules,
                                       EvolutionSize size, const FieldFeature& scene) const;

  EvolutionMapView map_;
  EvolutionOrbit camera_;
  float focalLength_ = 1.0F;
  float drop_ = 0.0F;
  float recentre_ = 0.0F;
  std::int32_t orbitAngle_ = 0;
};

} // namespace dwe::app
