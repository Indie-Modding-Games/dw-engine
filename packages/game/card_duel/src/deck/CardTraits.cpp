#include "CardTraits.hpp"

#include <CardDuelEffects.hpp>

#include <algorithm>
#include <array>

namespace dwe::game::card_duel {

namespace {

template <typename Enum>
bool is(std::uint8_t value, Enum wanted) {
  return value == static_cast<std::uint8_t>(wanted);
}

constexpr std::array AttackActions{ActionKind::SetOwnCircle, ActionKind::SetOwnTriangle,
                                   ActionKind::SetOwnCross};
constexpr std::array AttackSources{EffectSource::OwnCircle, EffectSource::OwnTriangle,
                                   EffectSource::OwnCross};

} // namespace

std::optional<std::uint8_t> typeAsked(const EffectScript& support) {
  constexpr std::size_t RightSide = 3;
  for (const EffectCondition& condition : support.conditions) {
    const EffectOperand& own = condition.operands.front();
    const EffectOperand& value = condition.operands.at(RightSide);
    if (is(own.source, EffectSource::OwnSpecialty) && is(value.source, EffectSource::Constant) &&
        is(condition.compare, EffectCompare::Equal)) {
      return static_cast<std::uint8_t>(value.value);
    }
  }
  return std::nullopt;
}

bool raisesAttack(const EffectScript& support, std::size_t attack) {
  return std::ranges::any_of(support.actions, [attack](const EffectAction& action) {
    const EffectOperand& amount = action.operands.front();
    const EffectOperand& base = action.operands.at(1);
    const bool all =
        is(action.kind, ActionKind::SetOwnAttacks) && is(base.source, EffectSource::OwnAttackEach);
    const bool one =
        is(action.kind, AttackActions.at(attack)) && is(base.source, AttackSources.at(attack));
    const bool more = (is(action.ops.front(), EffectOp::Add) && amount.value > 0) ||
                      (is(action.ops.front(), EffectOp::Multiply) && amount.value > 1);
    return (all || one) && more && is(amount.source, EffectSource::Constant);
  });
}

} // namespace dwe::game::card_duel
