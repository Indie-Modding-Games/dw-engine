#pragma once

#include "core/battle_context.hpp"

namespace dwe::game::battle {

// A ruleset's wild evolution (BattleSetup::wildForms, apps/docs/modules/game/battle.md «Wild
// evolution»); nothing while the battle has no WildEvolutionState.

// After damage was added to `id`: its one roll at half HP (or the low-HP battle's mark at its
// threshold), and an enemy whose change is coming keeps 1 HP, the rest held off.
void guardWildEvolution(BattleContext& context, FighterId id);
// Each frame, before the fighters: the low-HP battle's roll on the first frame, the wait for a calm
// frame, the freeze, the change and the freeze's end.
void tickWildEvolution(BattleContext& context);

} // namespace dwe::game::battle
