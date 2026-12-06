#pragma once

#include <GymRules.hpp>
#include <StatCountup.hpp>

#include <cstdint>
#include <optional>

namespace dwe::game::gym {

// What a session gave: the stats before it and its gains (trn_reward.c: TRN_award*TrainingGains).
struct Award {
  GymStats before{};
  GymStats gains{};
};

// Who a course moves: the partner, the tamer (the brains course) or the map's first character
// (NPC_ENTITIES[0], the teacher of the second brains course).
enum class Actor : std::uint8_t { Partner, Tamer, Teacher };

// What a session did, in the original's units, as the training check reads it (the gym's tests and
// dev.sh training-check): its frames, from the partner's arrival at the machine to the award; how
// far the partner got from where it arrived; and the ground it covered frame by frame, leaving out
// the laps that put it back (placePartner).
struct SessionRecord {
  std::int32_t frames = 0;
  std::int32_t maxOffset = 0;
  std::int32_t path = 0;
  // The stats before the session and its gains, once awarded.
  std::optional<Award> award;
};

// What the player pressed this frame.
struct GymInput {
  // Confirm newly pressed. With cancel, it ends the stats count at once.
  bool confirm = false;
  // Cancel newly pressed: it ends the session early and, with confirm, the stats count.
  bool cancel = false;
  // Cancel held (POLLED_INPUT & CANCEL_BUTTON): it also ends the session early.
  bool cancelHeld = false;
};

} // namespace dwe::game::gym
