#include "partner_walk_up.hpp"

#include <CoreLog.hpp>

#include <optional>
#include <utility>

#include "field/scene/FieldParts.hpp"

namespace dwe::app {

void sendPartnerToPlayer(game::field::Field& field) {
  if (!field.actors().partnerBeside()) {
    const game::field::PartnerRules& rules = field.rules().partner;
    field.actors().care().walkToRange(rules.walkDistance * rules.mover.radius);
  }
}

void releaseCareHold(FieldFeature& scene) {
  scene.parts().actors.playerSceneClip.setPlayerClip(std::nullopt);
  scene.parts().actors.partnerSceneClip.playPartnerClip(std::nullopt);
  scene.field().stage().holds().holdForCare(false);
}

bool PartnerWalkUp::tick(FieldFeature& scene, float seconds, session::GameSession* clock) {
  if (!walking_) {
    return false;
  }
  game::field::Field& field = scene.field();
  if (std::exchange(holdPending_, false)) {
    // partner.c:371-379: sub state 0 starts the walk clip unless the partner is beside the player
    // already; the player stands since the menu opened (tamer.c: tamerSetState(1), then 6). The
    // field's follow stops 2.5 to 3.5 radii away, so the partner walks on its own up to the
    // player.
    field.stage().holds().holdForCare(true);
    sendPartnerToPlayer(field);
  }
  scene.tick({}, seconds);
  if (clock != nullptr) {
    clock->tick(seconds);
  }
  scene.finishTick();
  if (field.actors().care().walking()) {
    return false;
  }
  // partner.c:380-396: sub state 1, the two look at each other until getPartnerTamerCloseness
  // gives 2.
  walking_ = false;
  field.actors().faceEachOther();
  core::logDebug("[port:partner_call] partnerTickPraiseScold (partner.c:386): the partner is "
                 "beside the player");
  return true;
}

} // namespace dwe::app
