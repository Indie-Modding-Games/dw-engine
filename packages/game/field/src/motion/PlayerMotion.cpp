#include <dwe/core/log.hpp>
#include <dwe/game/field/field.hpp>
#include <dwe/game/field/grid.hpp>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <optional>
#include <vector>

#include "motion/GroundMath.hpp"

namespace dwe::game::field {

namespace {

using assets::CollisionCell;
using scene::AnimationIntent;
using scene::Motion;
using scene::Transform;

// How many cells around a clicked cell to look for one the player can get to.
constexpr int ClickSearchCells = 3;

// The cells `ring` cells away from `centre`, around it.
std::vector<CollisionCell> ringAround(CollisionCell centre, int ring) {
  std::vector<CollisionCell> cells;
  for (int dz = -ring; dz <= ring; ++dz) {
    for (int dx = -ring; dx <= ring; ++dx) {
      if (std::max(std::abs(dx), std::abs(dz)) == ring) {
        cells.push_back({.column = centre.column + dx, .row = centre.row + dz});
      }
    }
  }
  return cells;
}

} // namespace

void Field::setInput(const FieldInput& input) {
  input_ = input;
  if (input.cancelTarget) {
    dropMoveTarget();
  }
  // A click while something holds the player is not a walk order: it would walk him once let go.
  if (input.moveTarget && !mapChangePending() && !scriptHeld_ && !careHeld_ &&
      itemHold_ == ItemHold::None) {
    planPath(*input.moveTarget);
  }
}

void Field::dropMoveTarget() {
  if (moveTarget_ || !path_.empty()) {
    core::logDebug("[field] the click-to-move target is dropped");
  }
  moveTarget_.reset();
  path_.clear();
  pathStallSeconds_ = 0.0F;
}

void Field::planPath(glm::vec3 target) {
  pathStallSeconds_ = 0.0F;
  planPath(moveTarget_, path_, world_->registry().get<Transform>(player_).position, target);
}

void Field::planPath(std::optional<glm::vec3>& moveTarget, std::vector<glm::vec3>& path,
                     glm::vec3 position, glm::vec3 target, bool allowTargetWarp) {
  moveTarget.reset();
  path.clear();
  const CollisionCell clicked = assets::collisionCellAt(target);
  // Paths do not cross warps other than the one clicked.
  const auto passable = [this, clicked, allowTargetWarp](CollisionCell cell) {
    return (allowTargetWarp && cell == clicked) || !keepsOff(collision_.trigger(cell).value_or(0));
  };
  // The clicked cell, or the nearest ring of cells around it with one the player can get to.
  for (int ring = 0; ring <= ClickSearchCells; ++ring) {
    path =
        findPath(collision_, position, ringAround(clicked, ring), rules_.player.radius, passable);
    if (path.empty()) {
      continue;
    }
    // In the clicked cell, the last step goes from its centre to the clicked point if nothing is in
    // the way.
    const glm::vec3 point{target.x, path.back().y, target.z};
    const glm::vec3 centre = path.back();
    const GridMove last =
        moveOnGrid(collision_, centre, ground(point) - ground(centre), rules_.player.radius);
    if (ring == 0 && !last.blockedX && !last.blockedZ) {
      path.push_back(point);
    }
    moveTarget = path.back();
    return;
  }
}

// tamer.c: tamerTickWalkingState: the direction pressed, relative to the camera, and run unless
// walk is held (walk is animation 2, run animation 3).
Field::Step Field::playerStep() {
  const float length = glm::length(input_.stick);
  if (length > rules_.input.deadZone) {
    moveTarget_.reset();
    path_.clear();
    const glm::vec3 right{-cameraForward_.z, 0.0F, cameraForward_.x};
    const glm::vec3 direction = (right * input_.stick.x) + (cameraForward_ * input_.stick.y);
    return {.direction = glm::normalize(ground(direction)), .run = input_.run};
  }
  if (!moveTarget_) {
    return {};
  }
  return {.direction = glm::vec2{0.0F}, .run = input_.run, .followPath = true};
}

bool Field::playerWantsToMove() const {
  return glm::length(input_.stick) > rules_.input.deadZone || moveTarget_.has_value();
}

std::int32_t Field::takeFrames(float seconds) {
  // A little slack, so that ticks adding up to a frame's length start it despite rounding.
  constexpr float Slack = 1e-4F;
  // A long tick (a debugger stop) runs this many frames at most and drops the rest.
  constexpr std::int32_t MaxFrames = 8;
  const float frame = rules_.transition.frameSeconds;
  // The engine's: the original reads the pad on its next frame, up to two of the console's
  // retraces later; a press from standing starts a frame at once.
  const bool wants = playerWantsToMove();
  if (wants && !playerPressed_ && playerMotion_ == Motion::Idle) {
    frameClock_ = std::max(frameClock_, frame);
  }
  playerPressed_ = wants;
  std::int32_t frames = 0;
  while (frameClock_ + Slack >= frame && frames < MaxFrames) {
    frameClock_ = std::max(0.0F, frameClock_ - frame);
    ++frames;
  }
  if (frames == MaxFrames) {
    frameClock_ = 0.0F;
  }
  frameClock_ += seconds;
  return frames;
}

void Field::movePlayer(std::int32_t frames) {
  if (frames > 0) {
    startGlide(playerGlide_, player_);
    for (std::int32_t frame = 0; frame < frames; ++frame) {
      stepPlayer(playerStep());
    }
    endGlide(playerGlide_, player_);
  }
  // The original faces the way the pad points even against a wall (tamer.c: setTamerDirection),
  // and keeps its walk or run animation playing at full speed there: it is the animation that moves
  // it (anim.c: applyRootMomentum), and the collision only cancels the movement.
  world_->registry().get<AnimationIntent>(player_) = {.motion = playerMotion_, .speedScale = 1.0F};
}

void Field::stepPlayer(const Step& step) {
  auto& transform = world_->registry().get<Transform>(player_);
  const MoverRules& mover = rules_.player;
  const float frame = rules_.transition.frameSeconds;
  // tamer.c: tamerTickWalkingState: with the pad pressed, run (animation 3), or walk (2) with walk
  // held; without it, stand (0).
  Motion wanted = Motion::Idle;
  if (step.direction != glm::vec2{0.0F} || step.followPath) {
    wanted = step.run ? Motion::Run : Motion::Walk;
  }
  // anim.c: startAnimation zeroes the root's momentum: the frame a clip starts, the player turns
  // but does not move.
  const bool starts = wanted != playerMotion_;
  playerMotion_ = wanted;
  if (wanted == Motion::Idle) {
    return;
  }
  const float distance = (wanted == Motion::Run ? mover.runSpeed : mover.walkSpeed) * frame;
  if (!step.followPath) {
    transform.yaw = turnToward(transform.yaw,
                               assets::yawOfDirection({step.direction.x, 0.0F, step.direction.y}),
                               mover.turnSpeed * frame);
    if (!starts) {
      walkForward(distance);
    }
    return;
  }
  if (starts) {
    return;
  }
  // Click-to-move, the engine's: the path's own steps, sliding along walls.
  const glm::vec3 start = transform.position;
  const glm::vec2 facing = followPath(transform.position, distance);
  if (facing == glm::vec2{0.0F}) {
    playerMotion_ = Motion::Idle;
    return;
  }
  // tamer.c: checkMapInteraction stops the player at an NPC (animFlag 2).
  if (npcs_.blocks(start, transform.position, mover.radius)) {
    transform.position = start;
  }
  transform.yaw = turnToward(transform.yaw, assets::yawOfDirection({facing.x, 0.0F, facing.y}),
                             mover.turnSpeed * frame);
  if (!moveTarget_) {
    return;
  }
  const float moved = groundDistance(transform.position, start);
  pathStallSeconds_ = moved < distance * StuckFraction ? pathStallSeconds_ + frame : 0.0F;
  if (pathStallSeconds_ > PathStallSeconds) {
    pathStallSeconds_ = 0.0F;
    if (!path_.empty()) {
      path_.erase(path_.begin());
    }
    if (path_.empty()) {
      moveTarget_.reset();
    }
  }
}

bool Field::playerTouchesSomeone(glm::vec3 from, glm::vec2 step) const {
  const float radius = rules_.player.radius;
  const glm::vec3 to = from + glm::vec3{step.x, 0.0F, step.y};
  if (npcs_.blocks(from, to, radius)) {
    return true;
  }
  // map.c: entityCheckEntityCollision: the player, in the field, touches the partner's square on
  // any side.
  const GroundSquare self{.centre = ground(to), .half = radius};
  const GroundSquare partner{.centre = ground(world_->registry().get<Transform>(partner_).position),
                             .half = rules_.partner.mover.radius};
  return squaresOverlap(self, partner);
}

void Field::walkForward(float distance) {
  auto& transform = world_->registry().get<Transform>(player_);
  const float radius = rules_.player.radius;
  const glm::vec3 start = transform.position;
  const glm::vec2 step = still(ground(assets::forwardOfYaw(transform.yaw)) * distance);
  // tamer.c: checkMapInteraction tests the whole step ahead (entityCheckCollision): the map first,
  // then the NPCs, past the partner (it is the test's source). An NPC stops the player (animFlag
  // 2); the map turns it aside (collisionGrace).
  if (!stepCollides(collision_, start, step, radius)) {
    // anim.c: applyRootMomentum: the whole step, the map tested no more.
    if (!npcs_.blocks(start, start + glm::vec3{step.x, 0.0F, step.y}, radius)) {
      transform.position += glm::vec3{step.x, 0.0F, step.y};
    }
    return;
  }
  // The grace counts the partner among what blocks a side. tamerTickWalkingState sets the pad's
  // rotation again next frame, so the turn does not add up.
  const Grace grace = collisionGrace(transform.yaw, distance, [&](glm::vec2 probe) {
    return stepCollides(collision_, start, probe, radius) || playerTouchesSomeone(start, probe);
  });
  transform.yaw = grace.yaw;
  // anim.c: applyRootMomentum moves by the step along the turned facing less the blocked sides'
  // parts and tests the map no more: a step aside of a wall's edge goes on until every side is
  // blocked (measured in trop01 at (2788, -1494): right turns to 0xA50 and goes (+78, +61) in 30
  // frames, not along the wall).
  transform.position += glm::vec3{grace.step.x, 0.0F, grace.step.y};
}

glm::vec2 Field::followPath(glm::vec3& position, float distance) {
  return followPath(moveTarget_, path_, position, distance);
}

glm::vec2 Field::followPath(std::optional<glm::vec3>& moveTarget, std::vector<glm::vec3>& path,
                            glm::vec3& position, float distance) {
  // Walks from waypoint to waypoint, carrying what is left of the tick's distance from one to the
  // next, so the player stays on the lines the path was planned on.
  glm::vec2 facing{0.0F};
  float left = distance;
  while (left > 0.0F && !path.empty()) {
    const glm::vec3 aim = path.front();
    const float away = groundDistance(aim, position);
    if (away <= WaypointReach) {
      path.erase(path.begin());
      continue;
    }
    facing = (ground(aim) - ground(position)) / away;
    const float length = std::min(left, away);
    const GridMove move = moveOnGrid(collision_, position, facing * length, rules_.player.radius);
    const bool blocked = move.blockedX || move.blockedZ;
    left -= blocked ? groundDistance(move.position, position) : length;
    position = move.position;
    if (!blocked) {
      if (length == away) {
        position.x = aim.x;
        position.z = aim.z;
        path.erase(path.begin());
      }
      continue;
    }
    if (groundDistance(aim, position) <= WaypointReach) {
      path.erase(path.begin());
      continue;
    }
    // A wall: sliding is all this tick can do. Pressed against it close to the end is there.
    if (path.size() == 1 && groundDistance(aim, position) <= rules_.input.arriveDistance) {
      path.clear();
    }
    break;
  }
  if (path.empty()) {
    moveTarget.reset();
  }
  return facing;
}

void Field::turnPlayerTo(glm::vec3 point) {
  auto& player = world_->registry().get<Transform>(player_);
  const glm::vec3 toPoint = point - player.position;
  if (toPoint.x != 0.0F || toPoint.z != 0.0F) {
    // At once (entityLookAtLocation): nothing to draw between the old facing and the new.
    player.yaw = assets::yawOfDirection(toPoint);
    player.previousYaw = player.yaw;
  }
}

} // namespace dwe::game::field
