#pragma once

#include <cstdint>

#include "motion/MotionSlots.hpp"

namespace dwe::game::story::motion {

// The orders that turn a character or play its clip where it stands (script_interp.c:
// scriptInstruction46to58 and scriptInstruction64to7E).
class PoseOrders {
public:
  // The slots and the port must outlive the orders.
  PoseOrders(MotionSlots& slots, ScriptCharactersPort& characters)
      : slots_{&slots}, characters_{&characters} {}

  // entity_look_at_entity: turns the character to where `target` stands now.
  void lookAt(std::int64_t character, std::int64_t target);
  // entity_set_rotation: the original's rotation, 4096 a turn.
  void setRotation(std::int64_t character, std::int64_t rotation);
  // reset_entity_origin: at once, no slot.
  void resetOrigin(std::int64_t character);
  // play_animation: at once, no slot.
  void playAnimation(std::int64_t character, std::int64_t animation);
  // The world froze for a talk: the talker and the player turn to each other
  // (script_interp.c: scriptPauseGame).
  void faceTalk(std::int64_t talker);

private:
  MotionSlots* slots_;
  ScriptCharactersPort* characters_;
};

} // namespace dwe::game::story::motion
