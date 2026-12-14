#pragma once

#include <BattleStrategies.hpp>
#include <RulesetRandom.hpp>

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>

namespace dwe::game::battle {

// The MP a move costs the partner (battle_main.c: BTL_isMoveUsable, BTL_setupMoveExecution): the
// sick or injured surcharge, then the brain discount, the same figure for the check and the
// payment.
std::int32_t partnerMpCost(const BattleRules& rules, std::int32_t cost, std::int32_t brain,
                           bool sickOrInjured);
// A cost as the fighter's traits leave it (mp_cost_percent): rounded, never below 1; a finisher's
// and Counter's stay.
std::int32_t traitMpCost(const Fighter& fighter, const BattleMove& move, std::int32_t cost);

// Whether `fighter` can use the move in `slot` now (battle_main.c: BTL_isMoveUsable): there is one,
// it is not the counter or a finisher, a support move has uses left, a move that needs a target has
// one, and the MP is enough.
bool moveUsable(const BattleView& view, FighterId fighter, std::size_t slot);

// The fighter a healing technique of `caster` helps: itself, or with `ally` the player side's
// standing fighter with the least share of its HP left.
FighterId healTarget(const BattleState& state, FighterId caster, bool ally);

// An enemy's technique weights with the ruleset's enemy_variety: a weak move it began last and
// waiting (an empty slot) weigh less; as they are while it is off.
void varyWeights(const EnemyVarietyRules& variety, const MoveCatalog& moves, const Fighter& self,
                 std::array<std::int32_t, EquippedSlots>& weights);

// The share of its full HP a fighter has left, in percent.
std::int32_t hpPercent(const Fighter& fighter);

// Whether a fighter left to itself wants the move now: a healing technique only while its target
// is below the move's ai_heal_below_percent; every other move always.
bool aiWantsMove(const BattleState& state, FighterId fighter, const BattleMove& move);

// The usable slots without the moves aiWantsMove turns down.
std::array<bool, EquippedSlots> aiUsableSlots(const BattleView& view, FighterId fighter,
                                              const std::array<bool, EquippedSlots>& usable);

// moveUsable for every equipped slot (battle_main.c: BTL_getUsableMoves).
std::array<bool, EquippedSlots> usableSlots(const BattleView& view, FighterId fighter);

// Whether any slot is usable (battle_main.c: BTL_hasAffordableMoves, which BTL_tickPartnerAI asks
// over the same marks before the partner picks a move).
bool anyUsable(const std::array<bool, EquippedSlots>& usable);

// One of the marked slots at random (battle_main.c: BTL_getRandomUsableMove): the marked ones in
// slot order, then one randomLimit over how many there are. Nothing, and no roll, when none is
// marked (the original would read past its list).
std::optional<std::size_t> randomUsableSlot(ruleset::Random& random,
                                            const std::array<bool, EquippedSlots>& usable);

} // namespace dwe::game::battle
