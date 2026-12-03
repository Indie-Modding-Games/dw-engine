#pragma once

#include <dwe/game/battle/battle.hpp>
#include <dwe/game/battle/flights.hpp>
#include <dwe/game/tournament/match_show.hpp>
#include <dwe/ruleset/random.hpp>
#include <dwe/session/battle_effects.hpp>

#include <array>
#include <cstdint>
#include <memory>
#include <optional>
#include <vector>

#include "battle_effect_bodies.hpp"
#include "fighter_figure.hpp"

namespace dwe::app {

// What a battle needs that its fighters' models give (battle_screen.cpp does the same): kept
// while the battle lives, by its address.
struct VersusArenaRig {
  const game::battle::Battle* battle = nullptr;
  std::unique_ptr<BattleEffectBodies> bodies;
  std::unique_ptr<game::battle::ScriptedFlights> flights;
};

// The battle the arena shows and how it follows it.
struct VersusArenaFight {
  std::vector<VersusArenaRig> rigs;
  // The battle on show, its techniques' effects and the frames they played.
  const game::battle::Battle* shown = nullptr;
  std::optional<session::BattleEffects> effects;
  std::uint64_t effectFrames = 0;
  std::vector<FighterFigure> figures;
  // The arena's camera (vs_combat.c: VS_tickFrame's camera, the tournament's STD_tickBattle) with
  // its own rolls: what one machine shows never touches the battle's.
  std::optional<game::tournament::MatchCamera> camera;
  ruleset::Random cameraRolls{1};
  std::array<std::optional<std::int32_t>, 2> attackFrames{};
  // The battle frame last shown: a frame the other machine held back shows nothing new.
  std::optional<std::int64_t> lastFrame;
};

} // namespace dwe::app
