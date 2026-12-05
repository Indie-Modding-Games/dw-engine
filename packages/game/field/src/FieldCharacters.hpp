#pragma once

#include <ActorSpacing.hpp>
#include <CareWalks.hpp>
#include <FieldBodies.hpp>
#include <FieldPartner.hpp>
#include <FieldTiming.hpp>
#include <GuestPlayers.hpp>
#include <HostPlayer.hpp>

namespace dwe::game::field {

class Field;

// The field's characters but the NPCs: the host's player and partner, the guests', where they
// stand against each other and how their frames are drawn.
class FieldCharacters {
public:
  FieldCharacters(Field& field, FieldBodies& bodies);
  // The parts point back at their field: it stays where it was built.
  FieldCharacters(const FieldCharacters&) = delete;
  FieldCharacters& operator=(const FieldCharacters&) = delete;

  [[nodiscard]] auto& host(this auto& self) { return self.host_; }
  [[nodiscard]] auto& partner(this auto& self) { return self.partner_; }
  [[nodiscard]] auto& guests(this auto& self) { return self.guests_; }
  [[nodiscard]] auto& spacing(this auto& self) { return self.spacing_; }
  [[nodiscard]] auto& timing(this auto& self) { return self.timing_; }
  [[nodiscard]] auto& care(this auto& self) { return self.care_; }
  // Whether the partner stands beside the player, closer than its walking distance (partner.c:
  // getPartnerTamerCloseness returns 2), as it comes to the player to sleep or to be praised.
  [[nodiscard]] bool partnerBeside() const;
  // The player turns to the partner at once (map.c: entityLookAtLocation); the partner already
  // looks at the player while it waits.
  void playerFacePartner();
  // The partner and the player turn to each other at once (partner.c: entityLookAtLocation on
  // both).
  void faceEachOther();

private:
  const FieldBodies* bodies_;
  HostPlayer host_;
  FieldPartner partner_;
  GuestPlayers guests_;
  ActorSpacing spacing_;
  FieldTiming timing_;
  CareWalks care_;
};

} // namespace dwe::game::field
