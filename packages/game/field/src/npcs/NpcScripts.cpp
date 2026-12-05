#include <CoreLog.hpp>
#include <NpcScripts.hpp>

#include <algorithm>

namespace dwe::game::field {

bool NpcScripts::setAutotalk(std::int32_t scriptId, bool autotalk) {
  auto* npc = roster_->find(scriptId);
  if (npc == nullptr) {
    core::logDebug("[port:npc] set_autotalk (script_interp.c:1998): no NPC with script id {}",
                   scriptId);
    return false;
  }
  core::logDebug("[port:npc] set_autotalk (script_interp.c:1998): script id {} autotalk {} -> {}",
                 scriptId, npc->autotalk, autotalk);
  npc->autotalk = autotalk;
  return true;
}

bool NpcScripts::restartPathAt(std::size_t slot) {
  auto* found = roster_->findSlot(slot);
  if (found == nullptr) {
    return false;
  }
  found->restart();
  return true;
}

bool NpcScripts::hold(std::int32_t scriptId, bool held) {
  auto* npc = roster_->find(scriptId);
  if (npc == nullptr) {
    core::logDebug("[port:npc] setMovementEnabled (overworld.c:1870): no NPC with script id {}",
                   scriptId);
    return false;
  }
  setHeld(*npc, held);
  return true;
}

void NpcScripts::holdAll(bool held) {
  core::logDebug("[port:npc] setMovementEnabled (overworld.c:1870): every NPC held {}", held);
  for (NpcOnMap& npc : roster_->all()) {
    setHeld(npc, held);
  }
}

void NpcScripts::setHeld(NpcOnMap& npc, bool held) {
  if (npc.held != held) {
    core::logDebug("[port:npc] setMovementEnabled (overworld.c:1887): script id {} held {}",
                   npc.scriptId, held);
  }
  if (npc.held && !held) {
    arrivals_ = true;
  }
  npc.held = held;
  if (held) {
    npc.restart();
  }
}

bool NpcScripts::restartPath(std::int32_t scriptId) {
  auto* npc = roster_->find(scriptId);
  if (npc == nullptr) {
    return false;
  }
  npc->restart();
  return true;
}

void NpcScripts::setOnScreen(scene::Entity entity, bool onScreen) {
  auto& npcs = roster_->all();
  const auto npc = std::ranges::find(npcs, entity, &NpcOnMap::entity);
  if (npc != npcs.end()) {
    npc->onScreen = onScreen;
  }
}

std::optional<std::int32_t> NpcScripts::scriptedAnimationOf(std::int32_t scriptId) const {
  const auto* npc = roster_->find(scriptId);
  return npc != nullptr ? std::optional{npc->scriptedAnimation} : std::nullopt;
}

std::optional<bool> NpcScripts::heldOf(std::int32_t scriptId) const {
  const auto* npc = roster_->find(scriptId);
  return npc != nullptr ? std::optional{npc->held} : std::nullopt;
}

bool NpcScripts::setScriptedAnimation(std::int32_t scriptId, std::int32_t animation) {
  auto* npc = roster_->find(scriptId);
  if (npc == nullptr) {
    core::logDebug("[port:npc] setActiveAnim (overworld.c:1783): no NPC with script id {}",
                   scriptId);
    return false;
  }
  core::logDebug("[port:npc] setActiveAnim (overworld.c:1783): script id {} animation {} -> {}",
                 scriptId, npc->scriptedAnimation, animation);
  npc->scriptedAnimation = animation;
  return true;
}

} // namespace dwe::game::field
