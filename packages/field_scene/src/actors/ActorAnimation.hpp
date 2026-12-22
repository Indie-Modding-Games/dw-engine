#pragma once

#include <FieldActor.hpp>
#include <SceneWorld.hpp>

#include <cstdint>

namespace dwe::app {

struct FieldCast;
struct FieldCore;
class PartnerFollowLook;
struct PartnerFollowLookState;

class ActorAnimation {
public:
  ActorAnimation(FieldCore& core, FieldCast& cast, PartnerFollowLook& partnerFollowLook,
                 PartnerFollowLookState& partnerFollowLookState)
      : core_(core), cast_(cast), partnerFollowLook_(partnerFollowLook),
        partnerFollowLookState_(partnerFollowLookState) {}
  // How fast the clip with the original's animation id carries the player or the partner over the
  // ground, world units a second: its root's speed (anim.c: applyRootMomentum); 0 without it.
  [[nodiscard]] float clipGroundSpeed(scene::Entity entity, std::uint32_t clip) const;
  // How fast the field walks or runs the player, the partner or a map NPC, world units a second.
  [[nodiscard]] float moverSpeed(scene::Entity entity, bool running) const;
  // Whether the clip a script last started on the player, the partner or a map NPC has played
  // through once (anim.c: animFrame reaching frameCount); true without such an actor.
  [[nodiscard]] bool clipPlayedThrough(scene::Entity entity) const;
  void animate(FieldActor& actor, double seconds);
  // Behind the game menu: the actor's idle clip from its start, played on by `seconds`
  // (setPartnerIdling; FieldClock::MenuRest).
  void restOnIdle(FieldActor& actor, double seconds);

private:
  // Picks the actor's clip and moves its player on.
  void advanceClip(FieldActor& actor, double seconds);
  // Plays the clip a script picked for the actor; false when it has none.
  bool animateScripted(FieldActor& actor, double seconds);
  // Plays the clip the battle holds the actor in; false when it holds none
  // (FieldFighters.cpp).
  bool animateFighter(FieldActor& actor) const;
  FieldCore& core_;
  FieldCast& cast_;
  PartnerFollowLook& partnerFollowLook_;
  PartnerFollowLookState& partnerFollowLookState_;
};

} // namespace dwe::app
