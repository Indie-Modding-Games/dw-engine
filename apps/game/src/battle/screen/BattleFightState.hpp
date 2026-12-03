#pragma once

#include <dwe/game/battle/battle.hpp>
#include <dwe/game/battle/flights.hpp>
#include <dwe/session/battle_effects.hpp>

#include <cstdint>
#include <optional>
#include <string>
#include <vector>

#include "battle_effect_bodies.hpp"
#include "battle_ground.hpp"
#include "battle_scene_view.hpp"
#include "fighter_figure.hpp"

namespace dwe::app {

// The battle on screen, what its effects read of the fighters, and the fighters as the field
// shows them.
struct BattleFight {
  std::optional<game::battle::Battle> battle;
  // data/battle's flattened_shots: each original type's shot sprite column, read on the first
  // battle; empty when the packs have none (an extraction made before dwx read it).
  std::optional<ShotColumns> shotColumns;
  // What the effects read of the fighters; it outlives effects.
  std::optional<BattleEffectBodies> bodies;
  std::optional<FighterGround> ground;
  std::optional<session::BattleEffects> effects;
  // The effects' frames so far, for the scene to tell a new frame from the same one shown again
  // (FieldScene::setEffects).
  std::uint64_t effectFrames = 0;
  // When the techniques' effects reach their targets (game::battle::ScriptedFlights), from the
  // effect scripts and the bodies.
  std::optional<game::battle::ScriptedFlights> flights;
  // Where the partner stood as the fight's last frame began: the player looks there
  // (tamerTickBattle runs before BTL_battleMain moves the fighters).
  std::optional<game::battle::Point> partnerBeforeFrame;
  std::uint32_t battlesStarted = 0;
  // The battle's map and the items its beaten enemies left: they land on the ground when the end
  // box closes (battle_ui.c: handleBattleEndBox calls spawnDroppedItems last).
  std::string map;
  std::vector<game::battle::Drop> drops;
  // The fighters as the field shows them, the partner first, from the battle's state while it runs
  // and as it left them until the end box closes; the NPC each enemy is.
  std::vector<FighterFigure> figures;
  std::vector<std::int32_t> enemyNpcs;
  // Who each fighter after the partner is drawn on: the enemies' NPCs, then the co-op allies'
  // slots (FieldScene::allyFighterSlot). The beaten enemies' figures are let go as they get up.
  std::vector<std::int32_t> fighterNpcs;
  std::uint32_t partnerStance = 0;
  // FLEE_DISABLED.
  bool fixedFight = false;
  bool ending = false;
  // The command strip goes back up before the battle ends.
  bool closing = false;
  std::optional<game::battle::Outcome> outcome;
  // Whether the battle on the end box was won: the field's music comes back when it closes.
  bool won = false;
};

} // namespace dwe::app
