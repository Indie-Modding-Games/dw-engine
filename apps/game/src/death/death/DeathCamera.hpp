#pragma once

#include <glm/glm.hpp>

#include <cstdint>

namespace dwe::app {

class DeathStage;
class FieldFeature;

// A camera of the death's scene: its eye and target, the projection and its distance.
struct DeathCameraView {
  glm::vec3 eye{0.0F};
  glm::vec3 target{0.0F, 0.0F, -1.0F};
  glm::mat4 projection{1.0F};
  float focalLength = 1000.0F;
};

// The death's camera (dooa.c: DOOA_updateCutsceneCamera): from the map's view round the partner
// and back.
class DeathCamera {
public:
  // The map's camera as it is (DOOA_CAMERA_START_VIEW).
  void captureMap(const FieldFeature& scene);
  // The map's camera with the picture centred and moved right by `offsetX` original pixels.
  void captureCentred(const FieldFeature& scene, std::int32_t offsetX);
  // The stage seen from where the captured camera stands.
  void lookFromStart(DeathStage& stage);
  // DOOA_updateCutsceneCamera: from the start view to round the partner standing at `feet` facing
  // `yaw`, over the frames from `start` to `end`.
  void move(DeathStage& stage, glm::vec3 feet, float yaw, std::int32_t start, std::int32_t end,
            std::int32_t frame);
  // The projection distance of the camera shown (VIEWPORT_DISTANCE), which sizes the flashes.
  [[nodiscard]] float focal() const { return focal_; }

private:
  DeathCameraView start_;
  float focal_ = 1000.0F;
};

} // namespace dwe::app
