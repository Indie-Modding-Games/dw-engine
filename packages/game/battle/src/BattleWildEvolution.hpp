#pragma once

#include <BattleCombatant.hpp>
#include <BattleExtraRules.hpp>
#include <BattleMoves.hpp>
#include <DigimonTable.hpp>

#include <cstdint>
#include <optional>

namespace dwe::game::battle {

// What a wild enemy turns into (apps/docs/modules/game/battle.md «Wild evolution»): the target's
// species, its stats `statPercent` of the enemy's (HP and MP up to 9999, the others up to
// `statCap` but never below the enemy's), full HP and MP, the enemy's bits, drop, charge mode and
// place. Its moves are the target entry's, else the first three techniques of the species' list
// and its last finisher. Nothing when the target is no higher level than the enemy or has no
// technique.
[[nodiscard]] std::optional<Combatant> wildFormOf(const Combatant& enemy,
                                                  const assets::DigimonRow& species,
                                                  const WildEvolutionTarget& target,
                                                  const MoveCatalog& catalog,
                                                  std::int32_t statPercent, std::int32_t statCap);

// The stat percent the rules give a form of `level` (100 when they name none).
[[nodiscard]] std::int32_t wildStatPercent(const WildEvolutionRules& rules, std::int32_t level);

} // namespace dwe::game::battle
