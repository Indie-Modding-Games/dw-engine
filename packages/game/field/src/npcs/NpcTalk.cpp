#include <CoreLog.hpp>
#include <NpcTalk.hpp>

#include "npcs/NpcGeometry.hpp"

namespace dwe::game::field {

const NpcOnMap* NpcTalk::inReach(GroundSquare player, glm::vec2 facing, bool stretched,
                                bool generous) const {
  glm::vec2 low = player.centre - glm::vec2{player.half};
  glm::vec2 high = player.centre + glm::vec2{player.half};
  if (stretched) {
    // map.c: entityCheckEntityCollision stretches the player's box toward the sides it faces.
    const float reach = generous ? GenerousTalkAhead : talkReach_;
    low.x -= facing.x < -AxisEpsilon ? reach : 0.0F;
    high.x += facing.x > AxisEpsilon ? reach : 0.0F;
    low.y -= facing.y < -AxisEpsilon ? reach : 0.0F;
    high.y += facing.y > AxisEpsilon ? reach : 0.0F;
    if (generous) {
      low -= glm::vec2{GenerousTalkAround};
      high += glm::vec2{GenerousTalkAround};
    }
  }
  for (const NpcOnMap& npc : roster_->all()) {
    if (!npc.collides()) {
      continue;
    }
    const GroundSquare other = squareOf(*world_, npc);
    if (spansOverlap(low.x, high.x, other.centre.x - other.half, other.centre.x + other.half) &&
        spansOverlap(low.y, high.y, other.centre.y - other.half, other.centre.y + other.half)) {
      // tamer.c: checkMapInteraction looks at the first NPC the player collides with only.
      return &npc;
    }
  }
  return nullptr;
}

bool NpcTalk::canTalkTo(GroundSquare player, glm::vec2 facing, bool generous) const {
  return inReach(player, facing, true, generous) != nullptr;
}

void NpcTalk::touchFromPlayer(GroundSquare player, glm::vec2 facing, bool standing, bool confirm,
                                bool generous) {
  const NpcOnMap* npc = inReach(player, facing, confirm && (standing || generous), generous);
  if (npc == nullptr) {
    return;
  }
  if (npc->autotalk || confirm) {
    const NpcContactCause cause = npc->autotalk ? NpcContactCause::Touch : NpcContactCause::Confirm;
    core::logDebug("[port:npc] checkMapInteraction (tamer.c:667): player {} script id {} (slot {})",
                   cause == NpcContactCause::Touch ? "touches" : "talks to", npc->scriptId,
                   npc->slot);
    note({.scriptId = npc->scriptId, .entity = npc->entity, .cause = cause});
  }
}

} // namespace dwe::game::field
