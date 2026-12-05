#pragma once

#include <StoryFrameSystems.hpp>

#include <cstdint>

#include "motion/MotionSlots.hpp"
#include "motion/MotionWaits.hpp"
#include "motion/MoveTicker.hpp"
#include "motion/PoseOrders.hpp"
#include "motion/SceneOrders.hpp"
#include "motion/ScriptActorsPort.hpp"
#include "motion/SlideOrders.hpp"
#include "motion/WalkOrders.hpp"

// The story's moves of the characters and the camera (script_interp.c: scriptInstruction46to58,
// scriptInstruction64to7E, tickScriptedMovement): an order fills the move slot of a character, or
// the camera's, and the slot is ticked once a frame of the original until its move is done;
// wait_for_entity waits for slots to empty. Positions and turns are in world space; the orders take
// the original's operands and turn them into it.
namespace dwe::game::story {

class ScriptMotion final : public ScriptFrameSystem {
public:
  // The ports must outlive the moves.
  ScriptMotion(ScriptCharactersPort& characters, ScriptScenePort& scene, MotionRules rules);
  ScriptMotion(ScriptActorsPort& actors, MotionRules rules) : ScriptMotion{actors, actors, rules} {}

  // The orders, by what they move.
  [[nodiscard]] motion::WalkOrders& walks() { return walks_; }
  [[nodiscard]] motion::SlideOrders& slides() { return slides_; }
  [[nodiscard]] motion::PoseOrders& poses() { return poses_; }
  [[nodiscard]] motion::SceneOrders& scene() { return scene_; }
  // wait_for_entity and the partner's sync.
  [[nodiscard]] motion::MotionWaits& waits() { return waits_; }
  // Whether the camera's slot still has a move (a wait on it, script_interp.c: WAIT_FOR_ENTITY 10).
  [[nodiscard]] bool cameraMoving() const { return slots_.holds(motion::CameraSlot); }

  void scriptBegins() override;
  void scriptFrame() override;
  void talkFrozen(std::int64_t talker) override;

private:
  motion::MotionSlots slots_;
  motion::MoveTicker ticker_;
  motion::WalkOrders walks_;
  motion::SlideOrders slides_;
  motion::PoseOrders poses_;
  motion::SceneOrders scene_;
  motion::MotionWaits waits_;
};

} // namespace dwe::game::story
