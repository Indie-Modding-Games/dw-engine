#pragma once

#include <dwe/session/field_items_adapter.hpp>

#include <cstdint>
#include <optional>

#include "sleep_steps.hpp"

namespace dwe::session {
class GameSession;
} // namespace dwe::session

namespace dwe::app {

class FieldFeature;

// Settling: the player's and the partner's clips before the fade out (SleepSteps). FadeTail: the
// player has control back, and the fade in draws its last frames. WaitingWorld: a co-op guest's
// dark screen until the world's morning.
enum class SleepPhase : std::uint8_t {
  Awake,
  FadingOut,
  Menu,
  FadingIn,
  FadeTail,
  WalkingUp,
  Settling,
  WaitingWorld
};

// Whether the player waits on a sleep in `phase`: the field and the game time wait meanwhile.
[[nodiscard]] constexpr bool sleepHoldsPlayer(SleepPhase phase) {
  return phase != SleepPhase::Awake && phase != SleepPhase::FadeTail;
}

// What a sleep does to the field while it runs (partner.c: partnerTickSleep in the field's
// state): the partner walks up to the player, the two play their clips (SleepSteps), the field
// runs on under the fades, and the two go back to the field with the player's control.
class SleepField {
public:
  // The phase the field's tick moved the sleep to.
  enum class Change : std::uint8_t { None, Settling, FadingOut };

  explicit SleepField(const game::partner::SleepScene& scene) : steps_(scene) {}

  // What the next tick does: hold the field and send the partner to the player, show the partner
  // standing for the fade in, give the two back with control.
  void hold() { pending_.hold = true; }
  void wake() { pending_.wake = true; }
  void release() { pending_.release = true; }

  // Ticks the field with no input and the game time stopped for `phase`, with `arrived`'s sound
  // once the partner is beside the player.
  Change tick(FieldFeature& scene, float seconds, SleepPhase phase,
              const std::optional<session::SoundCue>& arrived, session::GameSession& session);

private:
  struct Pending {
    bool hold = false;
    bool wake = false;
    bool release = false;
  };

  Change walkUp(FieldFeature& scene, float seconds, const std::optional<session::SoundCue>& arrived,
                session::GameSession& session);

  SleepSteps steps_;
  Pending pending_;
};

} // namespace dwe::app
