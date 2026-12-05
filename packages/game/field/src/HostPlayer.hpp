#pragma once

#include <FieldBodies.hpp>
#include <FieldInput.hpp>
#include <PlayerTrail.hpp>
#include <PlayerWalk.hpp>

#include <glm/vec3.hpp>

#include <cstdint>
#include <span>

namespace dwe::game::field {

class Field;

// The host's player on the field: its input, its walk and its way back.
class HostPlayer {
public:
  HostPlayer(Field& field, const FieldBodies& bodies);

  // Sets the intent for the next ticks.
  void setInput(const FieldInput& input);
  [[nodiscard]] auto& input(this auto& self) { return self.input_; }
  [[nodiscard]] CharacterState state() const;
  [[nodiscard]] scene::Entity entity() const { return bodies_->player; }
  // The player turns to `point` at once (tamerTickTakeChest: entityLookAtLocation on the chest).
  void turnTo(glm::vec3 point);
  [[nodiscard]] auto& walk(this auto& self) { return self.walk_; }
  // The ground waypoints left of the click-to-move path, for debug drawing.
  [[nodiscard]] std::span<const glm::vec3> path() const { return walk_.target().path(); }
  // Whether a click-to-move target is being followed.
  [[nodiscard]] bool hasMoveTarget() const { return walk_.target().active(); }
  // Drops the click-to-move target and its path: something took the player's control (a talk, a
  // menu, a gym course, a battle, a scene, a map change), and the player must not walk on to it
  // once it lets go. The field drops it by itself on every tick it holds the player.
  void dropMoveTarget();
  // The player's way back on this map (map.c: TAMER_WAYPOINT_*, TAMER_START_TILE).
  [[nodiscard]] auto& trail(this auto& self) { return self.trail_; }
  // How many frames of the original start on this tick of `seconds`.
  std::int32_t takeFrames(float seconds);
  // The frames' steps (tamer.c: tamerTickWalkingState and the animation's step).
  void move(std::int32_t frames);
  [[nodiscard]] auto& lastCell(this auto& self) { return self.lastCell_; }

private:
  Field* field_;
  const FieldBodies* bodies_;
  FieldInput input_;
  PlayerWalk walk_;
  assets::CollisionCell lastCell_;
  PlayerTrail trail_;
};

} // namespace dwe::game::field
