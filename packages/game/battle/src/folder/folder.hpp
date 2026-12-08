#pragma once

#include <BattleFolderState.hpp>
#include <BattleMoves.hpp>
#include <CoreError.hpp>

#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>

#include "core/battle_context.hpp"
#include "core/battle_system.hpp"

// What the rest of the battle asks of the Folder battle (apps/docs/architecture/folder-battle.md).
namespace dwe::game::battle {

[[nodiscard]] std::unique_ptr<BattleSystem> makeFolderBattle();

// orders/order_book.cpp: the trainer's orders (§2).
core::Result<void> folderOrder(BattleContext& context, std::size_t slot,
                               std::optional<FighterId> target, FighterId side);
void folderCancelOrders(BattleContext& context, FighterId side);
// orders/order_checks.cpp, §2.8, §4.6: the problem of an order of `slot` for `id` now, target
// aside.
[[nodiscard]] OrderProblem folderSlotProblem(const BattleState& state, const MoveCatalog& moves,
                                             const BattleRules& rules,
                                             const PartnerCondition& condition, FighterId id,
                                             std::size_t slot);
// techniques/techniques.cpp, costo-mp.md: what a technique costs a commanded fighter, with a sick
// or injured partner's surcharge.
[[nodiscard]] std::int32_t folderMpCost(const BattleRules& rules, const MoveCatalog& moves,
                                        MoveRef move, const PartnerCondition& condition);
// stances/stances.cpp
void folderSetStance(BattleContext& context, Stance stance, FighterId side);
// The stance `side` opens the battle in, with no event: nothing changed it.
void folderStartStance(BattleContext& context, Stance stance, FighterId side);
// A technique ordered from Guard stops protecting: a melee one makes it aggressive, the rest hold
// their ground (folder-battle.md §6).
void folderDropGuard(BattleContext& context, FighterId side, const BattleMove& move);

} // namespace dwe::game::battle
