#pragma once

#include <CoreMath.hpp>

#include <cstdint>
#include <optional>

#include "motion/ScriptActorsPort.hpp"
#include "motion/ScriptMoves.hpp"

namespace dwe::game::story::motion {

// Ticks the move of a slot one frame of the original (tamer.c: tickEntityWalkTo, tickEntityMoveTo
// and the rest of tickScriptedMovement's moves).
class MoveTicker {
public:
  // The ports must outlive the ticker.
  MoveTicker(ScriptCharactersPort& characters, ScriptScenePort& scene, MotionRules rules)
      : characters_{&characters}, scene_{&scene}, rules_{rules} {}

  // True when the slot's move is done.
  bool tick(MotionSlot& slot);
  // Turns a walker to its walk's point (tamer.c: tickEntityWalkTo, entityLookAtLocation); returns
  // that point, or nothing when the target left the map.
  std::optional<glm::vec3> faceWalkTarget(std::int64_t character, const Walk& move);
  [[nodiscard]] float walkSpeed(std::int64_t character, const Walk& move) const;

private:
  // The step of the slide in progress: the original keeps one for every slot (tamer.c:
  // MOVE_TO_DELTA_X and MOVE_TO_DELTA_Z, taken while PREVIOUS_CAMERA_POS_INITIALIZED is clear),
  // so a slide ordered while another runs goes on with that one's step, and the step is only
  // dropped when a slide gets there. Along an axis the step is `x`.
  struct SlideStep {
    float x = 0.0F;
    float z = 0.0F;
  };

  // Moves the camera by the mover's step since the frame before (tamer.c: moveCameraByDiff).
  void followWithCamera(MotionSlot& slot);
  bool tick(std::int64_t character, LookAt& move);
  bool tick(std::int64_t character, Walk& move);
  bool tick(std::int64_t character, MoveTo& move);
  bool tick(std::int64_t character, MoveToAxis& move);
  bool tick(std::int64_t character, Fall& move);
  bool tick(CameraPan& move);
  bool tick(std::int64_t object, SpriteMove& move);
  // One frame's step of a slide from `value` to `target` in `count` frames.
  [[nodiscard]] static float stepOf(float target, float value, std::int64_t count);
  [[nodiscard]] static float frames(std::int64_t count);

  ScriptCharactersPort* characters_;
  ScriptScenePort* scene_;
  MotionRules rules_;
  std::optional<SlideStep> slideStep_;
};

} // namespace dwe::game::story::motion
