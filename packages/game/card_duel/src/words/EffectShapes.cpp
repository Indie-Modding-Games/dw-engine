#include "EffectShapes.hpp"

#include <utility>

namespace dwe::game::card_duel {

namespace {

EffectSource sourceOf(EffectOperand operand) {
  return static_cast<EffectSource>(operand.source);
}

bool isConstant(EffectOperand operand) {
  return sourceOf(operand) == EffectSource::Constant;
}

bool isNumber(EffectOperand operand, std::int32_t value) {
  return isConstant(operand) && operand.value == value;
}

// Whether `op` with this second operand leaves the first one as it is.
bool isIdle(EffectOp op, EffectOperand operand) {
  const bool sums = op == EffectOp::Add || op == EffectOp::Subtract;
  return isNumber(operand, sums ? 0 : 1);
}

// `a op b` when one of the two does nothing.
std::optional<EffectOperand> single(EffectOperand a, EffectOp op, EffectOperand b) {
  if (isIdle(op, b)) {
    return a;
  }
  if (op == EffectOp::Add && isNumber(a, 0)) {
    return b;
  }
  return std::nullopt;
}

// The value an action writes, which its sum may start from.
EffectSource writtenBy(ActionKind kind) {
  const auto raw = static_cast<std::uint8_t>(kind);
  if (raw <= static_cast<std::uint8_t>(ActionKind::SetFoeAttacks)) {
    return static_cast<EffectSource>(raw + 1);
  }
  return EffectSource::Constant;
}

std::optional<ValueShape> withNumber(EffectOp op, std::int32_t number) {
  switch (op) {
  case EffectOp::Add:
    return ValueShape{.form = ValueForm::Plus, .number = number};
  case EffectOp::Subtract:
    return ValueShape{.form = ValueForm::Minus, .number = number};
  case EffectOp::Multiply:
    return ValueShape{.form = ValueForm::Times, .number = number};
  case EffectOp::Divide:
    return ValueShape{.form = ValueForm::Divided, .number = number};
  }
  return std::nullopt;
}

std::optional<ValueShape> pairShape(EffectOperand a, EffectOp op, EffectOperand b,
                                    EffectSource self) {
  const bool commutes = op == EffectOp::Add || op == EffectOp::Multiply;
  if (commutes && sourceOf(b) == self) {
    std::swap(a, b);
  }
  if (sourceOf(a) != self) {
    return std::nullopt;
  }
  if (isConstant(b)) {
    return withNumber(op, b.value);
  }
  if (!commutes) {
    return std::nullopt;
  }
  return ValueShape{.form = op == EffectOp::Add ? ValueForm::PlusSource : ValueForm::TimesSource,
                    .source = sourceOf(b)};
}

// (a first b) second c
std::optional<ValueShape> valueShape(const EffectAction& action, EffectSource self) {
  const EffectOperand a = action.operands[2];
  const EffectOperand b = action.operands[1];
  const EffectOperand c = action.operands[0];
  const auto first = static_cast<EffectOp>(action.ops[1]);
  const auto second = static_cast<EffectOp>(action.ops[0]);
  if (const auto left = single(a, first, b)) {
    const auto whole = single(*left, second, c);
    if (!whole) {
      return pairShape(*left, second, c, self);
    }
    if (isConstant(*whole)) {
      return ValueShape{.form = ValueForm::Constant, .number = whole->value};
    }
    return ValueShape{.form = ValueForm::Source, .source = sourceOf(*whole)};
  }
  if (isIdle(second, c)) {
    return pairShape(a, first, b, self);
  }
  if (first == EffectOp::Multiply && second == EffectOp::Add && isConstant(b) && !isConstant(a) &&
      sourceOf(c) == self) {
    return ValueShape{.form = ValueForm::PlusSourceTimes, .number = b.value, .source = sourceOf(a)};
  }
  return std::nullopt;
}

std::optional<EffectOperand> sideOf(const EffectCondition& condition, std::size_t side) {
  const std::size_t at = side * 3;
  const auto left = single(condition.operands[at], static_cast<EffectOp>(condition.ops[side * 2]),
                           condition.operands[at + 1]);
  if (!left) {
    return std::nullopt;
  }
  return single(*left, static_cast<EffectOp>(condition.ops[(side * 2) + 1]),
                condition.operands[at + 2]);
}

EffectCompare compareOf(const EffectCondition& condition) {
  const auto compare = static_cast<EffectCompare>(condition.compare);
  return compare == EffectCompare::Unset ? EffectCompare::Equal : compare;
}

EffectCompare turnedRound(EffectCompare compare) {
  switch (compare) {
  case EffectCompare::Less:
    return EffectCompare::Greater;
  case EffectCompare::LessEqual:
    return EffectCompare::GreaterEqual;
  case EffectCompare::Greater:
    return EffectCompare::Less;
  case EffectCompare::GreaterEqual:
    return EffectCompare::LessEqual;
  default:
    return compare;
  }
}

} // namespace

std::optional<ActionShape> shapeOf(const EffectAction& action) {
  const auto kind = static_cast<ActionKind>(action.kind);
  const auto value = valueShape(action, writtenBy(kind));
  if (!value) {
    return std::nullopt;
  }
  return ActionShape{.kind = kind, .value = *value};
}

std::optional<ConditionShape> shapeOf(const EffectCondition& condition) {
  const auto left = sideOf(condition, 0);
  const auto right = sideOf(condition, 1);
  const EffectCompare compare = compareOf(condition);
  if (!left || !right || isConstant(*left) || compare > EffectCompare::Equal) {
    return std::nullopt;
  }
  if (!isConstant(*right) && right->source < left->source) {
    return ConditionShape{
        .left = sourceOf(*right), .compare = turnedRound(compare), .right = *left};
  }
  return ConditionShape{.left = sourceOf(*left), .compare = compare, .right = *right};
}

} // namespace dwe::game::card_duel
