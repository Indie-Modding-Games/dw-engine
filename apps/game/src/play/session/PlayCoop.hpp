#pragma once

#include <CoopProtocol.hpp>
#include <dwe/game/field/npc_spawns.hpp>

#include <functional>
#include <optional>
#include <string_view>
#include <vector>

#include "coop/roam/CoopNpcMirror.hpp"
#include "coop/roam/CoopNpcPresence.hpp"
#include "coop/world/CoopContacts.hpp"
#include "play/PlayEvents.hpp"

namespace dwe::app {

// The co-op game's side of the play (coop/).
struct PlayCoop {
  // A battle the story asked for while held (StoryBattleHeld), until co-op takes it.
  void onEvent(const StoryBattleHeld& /*held*/) { battleHeld = true; }
  // A battle the story handed over (StoryBattleHanded), until co-op asks the host for it.
  void onEvent(const StoryBattleHanded& handed) { handedBattle = handed.battle; }

  std::function<bool(std::string_view to)> coopMapGate;
  std::optional<game::coop::PlayerId> coopGoTo;
  // The guest's field holds for the host's battle (holdForCoopBattle).
  bool coopBattleHold = false;
  bool worldShared = false;
  // PlayStart::coop and PlayStart::coopGuest of the start that built this game.
  bool coopGame = false;
  bool coopGuest = false;
  // The map edits this tick's scripts made, for co-op to share (takeCoopWorld).
  std::vector<game::coop::WorldEdit> coopMapEdits;
  CoopContacts coopContacts;
  // What other players' story changes do to this map's NPCs, and the map heads' spawns it reads
  // (field/npc_spawns, read on the first change).
  CoopNpcPresence coopNpcs;
  CoopNpcMirror coopNpcMirror;
  std::optional<std::vector<game::field::NpcSpawnRule>> npcSpawns;
  bool battleHeld = false;
  std::optional<HandedStoryBattle> handedBattle;
};

} // namespace dwe::app
