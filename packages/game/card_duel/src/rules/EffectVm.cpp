#include <CardDuelEffects.hpp>

#include <algorithm>
#include <array>

namespace dwe::game::card_duel {

namespace {

constexpr std::int32_t RoundTo = 10;

std::int32_t activeLevel(const PlayerState& player) {
  const CardRef active = player.active();
  return active == NoCard ? 0 : static_cast<std::int32_t>(player.card(active).creature.level);
}

std::int32_t evolveDepth(const PlayerState& player) {
  const CardRow& stack = player.zones.stack;
  switch (stack.emptyCount()) {
  case 0:
    return 1;
  case 1:
    return player.card(stack.at(StackSize - 1)).creature.level != Level::First ? 0 : NoOperand;
  default:
    return NoOperand;
  }
}

std::int32_t supportKind(const PlayerState& player) {
  const CardRef played = player.zones.played;
  if (played == NoCard) {
    return NoOperand;
  }
  switch (player.card(played).kind) {
  case CardKind::Creature:
    return 0;
  case CardKind::Option:
    return 1;
  default:
    return NoOperand;
  }
}

std::int32_t count(const CardRow& row) {
  return static_cast<std::int32_t>(row.count());
}

std::int32_t playerOperand(const PlayerState& player, EffectSource source, std::size_t slot) {
  const Fighter& fighter = player.fighter;
  switch (source) {
  case EffectSource::OwnSpecialty:
    return fighter.specialty;
  case EffectSource::OwnHp:
    return fighter.hpBeforeBattle;
  case EffectSource::OwnCircle:
  case EffectSource::OwnTriangle:
  case EffectSource::OwnCross:
    return fighter.attackDamage[(static_cast<std::size_t>(source) - 5) / 2];
  case EffectSource::OwnAttackEach:
    return fighter.attackDamage[slot];
  case EffectSource::OwnLevel:
    return activeLevel(player);
  case EffectSource::OwnEvolveDepth:
    return evolveDepth(player);
  case EffectSource::OwnUsedAttack:
    return fighter.usedAttack;
  case EffectSource::OwnHandCount:
    return count(player.zones.hand);
  case EffectSource::OwnPointCards:
    return count(player.zones.points);
  case EffectSource::OwnDiscardEmpty:
    return player.zones.discard.count() == 0 ? 1 : 0;
  case EffectSource::OwnDeckCount:
    return count(player.zones.deck);
  default:
    return 0;
  }
}

// The "foe" sources are each one above their "own" twin, except the ones below.
EffectSource ownTwin(EffectSource source) {
  switch (source) {
  case EffectSource::FoeSpecialty:
  case EffectSource::FoeHp:
  case EffectSource::FoeCircle:
  case EffectSource::FoeTriangle:
  case EffectSource::FoeCross:
  case EffectSource::FoeAttackEach:
  case EffectSource::FoeLevel:
  case EffectSource::FoeEvolveDepth:
  case EffectSource::FoeUsedAttack:
  case EffectSource::FoeHandCount:
  case EffectSource::FoePointCards:
  case EffectSource::FoeDeckCount:
    return static_cast<EffectSource>(static_cast<std::uint8_t>(source) - 1);
  default:
    return source;
  }
}

bool isFoeSource(EffectSource source) {
  return ownTwin(source) != source;
}

} // namespace

std::int32_t calcSupportValue(std::int32_t a, std::uint8_t op, std::int32_t b, std::int32_t cap) {
  switch (static_cast<EffectOp>(op)) {
  case EffectOp::Add:
    return std::min(a + b, cap);
  case EffectOp::Subtract:
    return a - b < 0 ? 0 : a - b;
  case EffectOp::Multiply:
    return std::min(a * b, cap);
  case EffectOp::Divide:
    if (a == 0 || b == 0) {
      return 0;
    }
    return std::max(a / b, RoundTo) / RoundTo * RoundTo;
  }
  return 0;
}

bool compareSupportValues(std::int32_t a, std::uint8_t compare, std::int32_t b) {
  switch (static_cast<EffectCompare>(compare)) {
  case EffectCompare::Less:
    return a < b;
  case EffectCompare::LessEqual:
    return a <= b;
  case EffectCompare::Greater:
    return a > b;
  case EffectCompare::GreaterEqual:
    return a >= b;
  case EffectCompare::NotEqual:
    return a != b;
  case EffectCompare::Equal:
  case EffectCompare::Unset:
    return a == b;
  }
  return false;
}

std::int32_t supportOperand(const DuelState& state, std::uint8_t self, EffectOperand operand,
                            std::size_t slot) {
  const auto source = static_cast<EffectSource>(operand.source);
  const std::uint8_t other = self ^ 1U;
  switch (source) {
  case EffectSource::Constant:
    return operand.value;
  case EffectSource::FoeSupportKind:
    return supportKind(state.player(other));
  case EffectSource::IsDefender:
    return self != state.turnPlayer ? 1 : 0;
  case EffectSource::Register:
    return state.supportRegister;
  default:
    break;
  }
  if (isFoeSource(source)) {
    return playerOperand(state.player(other), ownTwin(source), slot);
  }
  return playerOperand(state.player(self), source, slot);
}

bool runSupportEffect(EffectRun run, std::uint8_t self, const EffectScript& script) {
  const DuelState& state = run.state;
  const std::int32_t cap = state.rules.statCap;
  const auto value = [&](const auto& operands, const auto& ops, std::size_t at, std::size_t slot) {
    const std::int32_t a = supportOperand(state, self, operands[at], slot);
    const std::int32_t b = supportOperand(state, self, operands[at + 1], slot);
    const std::int32_t c = supportOperand(state, self, operands[at + 2], slot);
    return std::array{a, b, c,
                      calcSupportValue(calcSupportValue(a, ops[0], b, cap), ops[1], c, cap)};
  };
  for (const EffectCondition& condition : script.conditions) {
    const std::array<std::uint8_t, 2> left{condition.ops[0], condition.ops[1]};
    const std::array<std::uint8_t, 2> right{condition.ops[2], condition.ops[3]};
    if (!compareSupportValues(value(condition.operands, left, 0, 0)[3], condition.compare,
                              value(condition.operands, right, 3, 0)[3])) {
      return false;
    }
  }
  for (const EffectAction& action : script.actions) {
    const auto actionValue = [&](std::size_t slot) {
      const auto v = value(action.operands, std::array<std::uint8_t, 2>{0, 0}, 0, slot);
      return calcSupportValue(calcSupportValue(v[2], action.ops[1], v[1], cap), action.ops[0], v[0],
                              cap);
    };
    const auto kind = static_cast<ActionKind>(action.kind);
    if (kind == ActionKind::SetOwnAttacks || kind == ActionKind::SetFoeAttacks) {
      const std::array<std::int32_t, AttackCount> values{actionValue(0), actionValue(1),
                                                         actionValue(2)};
      for (std::size_t slot = 0; slot < AttackCount; ++slot) {
        applySupportAction(run, self, action.kind, values[slot], slot);
      }
    } else {
      applySupportAction(run, self, action.kind, actionValue(0), 0);
    }
  }
  return true;
}

} // namespace dwe::game::card_duel
