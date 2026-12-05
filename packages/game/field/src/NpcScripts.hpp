#pragma once

#include <NpcRoster.hpp>

#include <cstddef>
#include <cstdint>
#include <optional>
#include <utility>

namespace dwe::game::field {

// What the scripts set on the NPCs on the map: holds, animations, autotalk, restarts and whether
// each one shows in the window.
class NpcScripts {
public:
  // The roster must outlive these.
  explicit NpcScripts(NpcRoster& roster) : roster_{&roster} {}

  // Holds an NPC still for a script, or lets it go (overworld.c: setMovementEnabled, stopAnim):
  // held, it stands idle; holding it starts its path over (clearMapAITable). False when no NPC has
  // that script id.
  bool hold(std::int32_t scriptId, bool held);
  // The same for every NPC on the map (setMovementEnabled(-1, ...)).
  void holdAll(bool held);
  // A script plays the NPC's animation `animation` (overworld.c: setActiveAnim, NPC_ACTIVE_ANIM):
  // while it is not 0 the NPC's own tick leaves it to the script. False when no NPC has that
  // script id.
  bool setScriptedAnimation(std::int32_t scriptId, std::int32_t animation);
  // set_autotalk. False when no NPC has that script id.
  bool setAutotalk(std::int32_t scriptId, bool autotalk);
  // The animation a script left on an NPC (setScriptedAnimation), or nothing without such an NPC.
  [[nodiscard]] std::optional<std::int32_t> scriptedAnimationOf(std::int32_t scriptId) const;
  // Whether a script holds an NPC still (hold), or nothing without such an NPC.
  [[nodiscard]] std::optional<bool> heldOf(std::int32_t scriptId) const;
  // Starts an NPC's path and reaction to the player over, as a hold does (clearMapAITable), after
  // something else moved it. False when no NPC has that script id.
  bool restartPath(std::int32_t scriptId);
  // restartPath by slot.
  bool restartPathAt(std::size_t slot);

  // Whether the NPC on this entity shows in the window (entity.isOnScreen, which overworld.c:
  // NPCEntityTickOverworld works out at the end of each of its ticks with entityIsOffScreen). One
  // that does not is out of every collision and touch until it shows again (utils2.c: isInvisible,
  // as map.c: entityCheckCollision asks it). An NPC shows until the field's view says otherwise.
  void setOnScreen(scene::Entity entity, bool onScreen);

  // An NPC was put on the map.
  void noteArrival() { arrivals_ = true; }
  // Whether an NPC was put on the map or let go since the last call: the field then checks that
  // nobody stands in anybody (ActorSpacing::releaseHandoff).
  [[nodiscard]] bool takeArrivals() { return std::exchange(arrivals_, false); }

private:
  void setHeld(NpcOnMap& npc, bool held);

  NpcRoster* roster_;
  bool arrivals_ = false;
};

} // namespace dwe::game::field
