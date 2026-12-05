#pragma once

#include <FieldBodies.hpp>
#include <SceneComponents.hpp>

namespace dwe::game::field {

class Field;

// A character's glide over a frame of the original's ticks: from where it was drawn when the frame
// began to where the frame's step left it.
struct FrameGlide {
  scene::Pose from;
  scene::Pose to;
  float seconds = 0.0F;
  bool on = false;
};

// The field's ticks against the original's frames: the drawn glides, the game time and the free
// field.
class FieldTiming {
public:
  FieldTiming(Field& field, const FieldBodies& bodies) : field_(&field), bodies_(&bodies) {}

  // Starts a tick of every character's transform without moving it. The game calls it at the start
  // of every tick; when the field's own tick follows, a frame's glide goes on. On the ticks the
  // field does not run (a battle, the evolution, a sleep, the fishing, a menu, an item's notice)
  // what they draw is where they stand, not a move from an older tick nor the rest of a frame's
  // glide, and the glides end.
  void settle();
  // The field's own tick starts; game time has not run in it yet.
  void beginTick(float seconds);
  // Where to draw a character between the last two ticks (alpha from core::FixedStep). While the
  // last thing that moved the player or the partner was a frame's step, it glides over the frame's
  // ticks from where it was drawn when the frame began to where the step left it, so the steps
  // look smooth; anything else is drawn as scene::interpolate draws it. With smooth motion off
  // every character is drawn where its last tick left it, as the original draws its frames.
  [[nodiscard]] scene::Pose drawnPose(scene::Entity entity, float alpha) const;
  // Smooth motion (the engine's, on by default): drawnPose glides and interpolates. The logic is
  // the same either way; only the drawing changes.
  [[nodiscard]] auto& smoothMotion(this auto& self) { return self.smooth_; }
  // Whether game time ran during the last tick. The field has no clock of its own: whoever owns the
  // game clock (ruleset::GameClock) advances it by the tick only then. The original stops game
  // time for a map change, from the warp until the fade in gives the player back control (tamer.c:
  // stopGameTime, startGameTime).
  [[nodiscard]] auto& gameTimeRan(this auto& self) { return self.gameTimeRan_; }
  // Whether the last tick let the player move freely (no script, care scene, map change, choice or
  // fade holding him), when a click on the ground may become a walk order.
  [[nodiscard]] bool& playerFree() { return free_; }
  [[nodiscard]] bool playerFree() const { return free_; }
  // A frame's steps of the player or the partner begin and end.
  void startGlide(scene::Entity entity);
  void endGlide(scene::Entity entity);
  void stopGlides();

private:
  Field* field_;
  const FieldBodies* bodies_;
  FrameGlide player_;
  FrameGlide partner_;
  // Whether the field's tick ran since the last settle: the glides go on only then.
  bool ran_ = false;
  bool smooth_ = true;
  float tickSeconds_ = 0.0F;
  bool gameTimeRan_ = false;
  bool free_ = false;
};

} // namespace dwe::game::field
