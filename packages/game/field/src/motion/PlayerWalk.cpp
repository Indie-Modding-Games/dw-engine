#include <Field.hpp>
#include <FieldGrid.hpp>
#include <PlayerWalk.hpp>

#include <algorithm>

#include "motion/GroundMath.hpp"

namespace dwe::game::field {

using scene::Motion;
using scene::Transform;

WalkStep stickStep(const StageCamera& camera, const FieldInput& input, float deadZone) {
  if (glm::length(input.stick) <= deadZone) {
    return {};
  }
  const glm::vec3 forward = camera.forward();
  const glm::vec3 right{-forward.z, 0.0F, forward.x};
  const glm::vec3 direction = (right * input.stick.x) + (forward * input.stick.y);
  return {.direction = glm::normalize(ground(direction)),
          .run = input.run,
          .sprint = input.run && input.sprint};
}

bool PlayerWalk::wants(const FieldInput& input, float deadZone) const {
  return glm::length(input.stick) > deadZone || target_.active();
}

std::int32_t PlayerWalk::takeFrames(float seconds, float frame, bool wants) {
  // A little slack, so that ticks adding up to a frame's length start it despite rounding.
  constexpr float Slack = 1e-4F;
  // A long tick (a debugger stop) runs this many frames at most and drops the rest.
  constexpr std::int32_t MaxFrames = 8;
  // The engine's: the original reads the pad on its next frame, up to two of the console's
  // retraces later; a press from standing starts a frame at once.
  if (wants && !pressed_ && motion_ == Motion::Idle) {
    clock_ = std::max(clock_, frame);
  }
  pressed_ = wants;
  std::int32_t frames = 0;
  while (clock_ + Slack >= frame && frames < MaxFrames) {
    clock_ = std::max(0.0F, clock_ - frame);
    ++frames;
  }
  if (frames == MaxFrames) {
    clock_ = 0.0F;
  }
  clock_ += seconds;
  return frames;
}

void PlayerWalk::restart(float frame) {
  motion_ = Motion::Idle;
  clock_ = frame;
}

void PlayerWalk::step(const Field& field, Transform& transform, const WalkStep& step,
                      const WalkTouch& touches) {
  const MoverRules& mover = field.rules().player;
  const float frame = field.rules().transition.frameSeconds;
  // tamer.c: tamerTickWalkingState: with the pad pressed, run (animation 3), or walk (2) with walk
  // held; without it, stand (0).
  Motion wanted = Motion::Idle;
  if (step.direction != glm::vec2{0.0F} || step.followPath) {
    wanted = step.run ? Motion::Run : Motion::Walk;
  }
  // anim.c: startAnimation zeroes the root's momentum: the frame a clip starts, the player turns
  // but does not move.
  const bool starts = wanted != motion_;
  motion_ = wanted;
  if (wanted == Motion::Idle) {
    return;
  }
  const float speed = wanted == Motion::Run
                          ? mover.runSpeed * (step.sprint ? SprintSpeedFactor : 1.0F)
                          : mover.walkSpeed;
  const float distance = speed * frame;
  if (!step.followPath) {
    transform.yaw = turnToward(transform.yaw,
                               assets::yawOfDirection({step.direction.x, 0.0F, step.direction.y}),
                               mover.turnSpeed * frame);
    if (!starts) {
      walkForward(field, transform, distance, touches);
    }
    return;
  }
  if (starts) {
    return;
  }
  // Click-to-move, the engine's: the path's own steps, sliding along walls.
  const glm::vec3 start = transform.position;
  const glm::vec2 facing = target_.follow(field, transform.position, distance);
  if (facing == glm::vec2{0.0F}) {
    motion_ = Motion::Idle;
    return;
  }
  // tamer.c: checkMapInteraction stops the player at an NPC (animFlag 2).
  if (field.npcs().walk().blocks(start, transform.position, mover.radius)) {
    transform.position = start;
  }
  transform.yaw = turnToward(transform.yaw, assets::yawOfDirection({facing.x, 0.0F, facing.y}),
                             mover.turnSpeed * frame);
  if (target_.active()) {
    target_.noteProgress(groundDistance(transform.position, start), distance, frame);
  }
}

void PlayerWalk::walkForward(const Field& field, Transform& transform, float distance,
                             const WalkTouch& touches) const {
  const assets::MapCollision& collision = field.terrain().collision();
  const float radius = field.rules().player.radius;
  const glm::vec3 start = transform.position;
  const glm::vec2 step = still(ground(assets::forwardOfYaw(transform.yaw)) * distance);
  const auto npcBlocks = [&field, start, radius](glm::vec2 probe) {
    return field.npcs().walk().blocks(start, start + glm::vec3{probe.x, 0.0F, probe.y}, radius);
  };
  // tamer.c: checkMapInteraction tests the whole step ahead (entityCheckCollision): the map first,
  // then the NPCs, past the partner (it is the test's source). An NPC stops the player (animFlag
  // 2); the map turns it aside (collisionGrace).
  if (!stepCollides(collision, start, step, radius)) {
    // anim.c: applyRootMomentum: the whole step, the map tested no more.
    if (!npcBlocks(step)) {
      transform.position += glm::vec3{step.x, 0.0F, step.y};
    }
    return;
  }
  // tamerTickWalkingState sets the pad's rotation again next frame, so the turn does not add up.
  const Grace grace = collisionGrace(transform.yaw, distance, [&](glm::vec2 probe) {
    return stepCollides(collision, start, probe, radius) || npcBlocks(probe) ||
           (touches && touches(start, probe));
  });
  transform.yaw = grace.yaw;
  // anim.c: applyRootMomentum moves by the step along the turned facing less the blocked sides'
  // parts and tests the map no more: a step aside of a wall's edge goes on until every side is
  // blocked (measured in trop01 at (2788, -1494): right turns to 0xA50 and goes (+78, +61) in 30
  // frames, not along the wall).
  transform.position += glm::vec3{grace.step.x, 0.0F, grace.step.y};
}

} // namespace dwe::game::field
