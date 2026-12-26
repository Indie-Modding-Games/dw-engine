#pragma once

#include <cstdint>
#include <optional>

#include "core/battle_context.hpp"

// What stops a fighter's steps on the battle ground (map.c: entityCheckCollision) and the turns a
// blocked fighter takes.
namespace dwe::game::battle {

// What stops a step (map.c: entityCheckCollision returns 11, 10 or the entity's index).
enum class Blocker : std::uint8_t { None, CombatArea, Map, Fighter };

// map.c: entityCheckCollision on the fighter itself: what stops its next step facing `facing`.
Blocker checkStep(BattleContext& context, FighterId id, Facing facing,
                  std::optional<FighterId> ignored = std::nullopt);
// map.c: collisionGrace: a blocked fighter turns a little toward a free way; `ignored` does not
// block it.
void collisionGrace(BattleContext& context, FighterId id,
                    std::optional<FighterId> ignored = std::nullopt);
// battle_main.c: BTL_backAwayFromTarget: a fighter turns its back on its target.
void turnAway(BattleContext& context, FighterId id, std::int32_t original, std::int32_t away,
              std::int32_t targetAngle);
// Moves a fighter `step` units along its facing if nothing stops the step.
void moveAlongFacing(BattleContext& context, FighterId id, std::int32_t step, bool gated);
// Brings a living fighter the screen shows nothing of back toward where the fight started, a step a
// frame, until some of it shows (an engine improvement, #595).
void returnToView(BattleContext& context);

} // namespace dwe::game::battle
