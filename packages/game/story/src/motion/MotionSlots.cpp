#include "motion/MotionSlots.hpp"

#include <CoreLog.hpp>

#include "motion/MoveTicker.hpp"
#include "motion_messages.hpp"

namespace dwe::game::story::motion {

namespace messages = motion_messages;

namespace {

// The slots below this are the characters', which go back to their first animation when a turn or
// a walk ends (script_interp.c: tickScriptedMovement).
constexpr std::int64_t FirstNonCharacterSlot = CameraSlot;
constexpr std::int64_t RestingAnimation = 0;

} // namespace

std::optional<std::int64_t> MotionSlots::slotFor(std::string_view order,
                                                 std::int64_t character) const {
  const std::optional<std::int64_t> slot = characters_->slotOf(character);
  if (!slot) {
    core::logDebug("{}", messages::formatMessage(messages::NotOnMap, order, character));
  }
  return slot;
}

void MotionSlots::fill(std::int64_t slot, std::int64_t character, Move move) {
  core::logDebug("{}",
                 messages::formatMessage(messages::SlotFilled, move.index(), slot, character));
  slots_.insert_or_assign(
      slot, MotionSlot{.character = character, .move = move, .cameraFrom = std::nullopt});
}

void MotionSlots::release() {
  core::logDebug("{}", messages::formatMessage(messages::SlotsCleared, slots_.size()));
  // The original leaves a character it stops here walking on its animation until the script lets
  // go: the glide stops and the walk clip's own root motion carries it on.
  for (const auto& [index, slot] : slots_) {
    if (index < FirstNonCharacterSlot && characters_->slotOf(slot.character)) {
      characters_->drive(slot.character, {}, Glide::Walk);
    }
  }
  slots_.clear();
}

void MotionSlots::tick(MoveTicker& ticker) {
  // Each slot in order, as tickScriptedMovements does; a slot a move fills while ticking waits
  // for the next frame.
  for (auto it = slots_.begin(); it != slots_.end();) {
    if (!ticker.tick(it->second)) {
      ++it;
      continue;
    }
    core::logDebug("{}",
                   messages::formatMessage(messages::SlotDone, it->first, it->second.character));
    const bool resting = it->first < FirstNonCharacterSlot &&
                         !std::holds_alternative<MoveTo>(it->second.move) &&
                         !std::holds_alternative<MoveToAxis>(it->second.move) &&
                         !std::holds_alternative<Fall>(it->second.move);
    if (resting && characters_->slotOf(it->second.character)) {
      // The resting animation carries nobody: a walk a turn took the slot from stops here, as the
      // original's walk clip stops carrying the character when the turn ends.
      characters_->drive(it->second.character, {}, Glide::Walk);
      characters_->animate(it->second.character, RestingAnimation);
    }
    it = slots_.erase(it);
  }
}

} // namespace dwe::game::story::motion
