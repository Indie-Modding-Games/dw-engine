#pragma once

#include <FieldInput.hpp>
#include <MoveTarget.hpp>
#include <SceneComponents.hpp>

#include <glm/vec2.hpp>
#include <glm/vec3.hpp>

#include <cstdint>
#include <functional>

namespace dwe::game::field {

class Field;
class StageCamera;

// One frame's walk order: a heading pressed on the stick, or the click-to-move path.
// How much faster a sprint is than a run (apps/docs/guides/quality-of-life.md).
inline constexpr float SprintSpeedFactor = 1.4F;

struct WalkStep {
  glm::vec2 direction{};
  bool run = false;
  bool sprint = false;
  bool followPath = false;
};

// tamer.c: tamerTickWalkingState: the direction pressed, relative to the camera, and run unless
// walk is held (walk is animation 2, run animation 3). Nothing inside the dead zone.
[[nodiscard]] WalkStep stickStep(const StageCamera& camera, const FieldInput& input,
                                 float deadZone);

// What else than the NPCs stops a step of the collision grace.
using WalkTouch = std::function<bool(glm::vec3 from, glm::vec2 step)>;

// A player walking on the field, frame by frame: its motion, its frame clock and its click-to-move
// target.
class PlayerWalk {
public:
  [[nodiscard]] bool wants(const FieldInput& input, float deadZone) const;
  // The whole frames this tick runs.
  std::int32_t takeFrames(float seconds, float frame, bool wants);
  void step(const Field& field, scene::Transform& transform, const WalkStep& step,
            const WalkTouch& touches);
  // Standing, with a frame due at once.
  void restart(float frame);
  [[nodiscard]] auto& motion(this auto& self) { return self.motion_; }
  [[nodiscard]] auto& target(this auto& self) { return self.target_; }

private:
  void walkForward(const Field& field, scene::Transform& transform, float distance,
                   const WalkTouch& touches) const;

  scene::Motion motion_ = scene::Motion::Idle;
  bool pressed_ = false;
  float clock_ = 0.0F;
  MoveTarget target_;
};

} // namespace dwe::game::field
