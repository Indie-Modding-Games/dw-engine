#pragma once

#include <CoreMath.hpp>
#include <NpcRoster.hpp>
#include <NpcValues.hpp>
#include <SceneWorld.hpp>

#include <span>
#include <vector>

namespace dwe::game::field {

// The player's touches of and talks to the NPCs on the map (tamer.c: checkMapInteraction), and
// the NPCs' own touches of the player.
class NpcTalk {
public:
  // The world and the roster must outlive these.
  NpcTalk(const scene::World& world, const NpcRoster& roster, float talkReach)
      : world_{&world}, roster_{&roster}, talkReach_{talkReach} {}

  // The player's side (tamer.c: checkMapInteraction): the NPC under the player's square, reaching
  // talkReach further the way it faces when confirm is pressed while standing. A touch when it has
  // autotalk, a talk when confirm is pressed and it has not. With `generous` (Field::
  // setGenerousTalk), a confirm reaches GenerousTalkAround further on every side and
  // GenerousTalkAhead the way it faces, standing or not.
  void touchFromPlayer(GroundSquare player, glm::vec2 facing, bool standing, bool confirm,
                       bool generous = false);
  // Whether a confirm pressed now, standing, would talk to an NPC (touchFromPlayer, no contact).
  [[nodiscard]] bool canTalkTo(GroundSquare player, glm::vec2 facing, bool generous = false) const;

  // An NPC's section should run.
  void note(const NpcContact& contact) { contacts_.push_back(contact); }
  // The touches and talks since clearContacts.
  [[nodiscard]] std::span<const NpcContact> contacts() const { return contacts_; }
  void clearContacts() { contacts_.clear(); }

private:
  // The first NPC the player's square meets, stretched as a confirm stretches it when `stretched`.
  [[nodiscard]] const NpcOnMap* inReach(GroundSquare player, glm::vec2 facing, bool stretched,
                                        bool generous) const;

  const scene::World* world_;
  const NpcRoster* roster_;
  float talkReach_;
  std::vector<NpcContact> contacts_;
};

} // namespace dwe::game::field
