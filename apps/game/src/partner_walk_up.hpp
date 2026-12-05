#pragma once

#include <GameSession.hpp>

#include "field/FieldFeature.hpp"

namespace dwe::app {

// Unless the partner is beside the player already, sends it straight up to the player (the field's
// follow stops 2.5 to 3.5 radii away, so it walks on its own).
void sendPartnerToPlayer(game::field::Field& field);

// Ends a care scene's hold: the player and the partner take their field clips back and the field
// lets them go (partner.c: the partner's state 1 and the player's state 0).
void releaseCareHold(FieldFeature& scene);

// The partner comes to the player before it is praised or scolded (partner.c:
// partnerTickPraiseScold, sub states 0 and 1): the field holds the player, and the partner, unless
// it is beside the player already, walks straight up to it until it is beside
// (getPartnerTamerCloseness gives 2), the two looking at each other.
class PartnerWalkUp {
public:
  void start() {
    walking_ = true;
    holdPending_ = true;
  }
  [[nodiscard]] bool walking() const { return walking_; }

  // One field tick with no input while the partner walks up; true on the tick it arrives, when the
  // two have turned to each other. The game time runs with `clock`, and stands still without one.
  bool tick(FieldFeature& scene, float seconds, session::GameSession* clock);

private:
  bool walking_ = false;
  // Whether the next tick holds the field and sends the partner to the player.
  bool holdPending_ = false;
};

} // namespace dwe::app
