#include <CardDuelEffects.hpp>

#include <algorithm>
#include <array>
#include <utility>

#include "Zones.hpp"

namespace dwe::game::card_duel {

namespace {

// The priority of each cross effect (CROSS_EFFECT_ICONS).
constexpr std::array<std::int8_t, 16> CrossPriority{0, 2, 1, 1, 1, 1, 1, 1, 1, 2, 3, 1, 1, 1, 1, 1};
constexpr std::int8_t TopPriority = 3;
constexpr std::int32_t CrashHp = 10;
constexpr std::size_t CrossSlot = 2;
constexpr std::size_t SlotCount = 6;

struct EffectSlot {
  const EffectScript* script = nullptr;
  std::int8_t order = 0;
  std::uint8_t crossEffect = 0;
};

void resetForBattle(Fighter& fighter) {
  fighter.hpBeforeBattle = fighter.hp;
  fighter.damageTaken = 0;
  fighter.attackDamage = fighter.baseAttacks;
  fighter.flags = {};
}

// Slots 0-1: the option cards, 2-3: the creature cards' supports, 4-5: the cross effects; the
// even ones are the turn player's.
std::array<EffectSlot, SlotCount> fillSlots(EffectRun run) {
  std::array<EffectSlot, SlotCount> slots{};
  const DuelState& state = run.state;
  for (std::uint8_t i = 0; i < 2; ++i) {
    const auto player = static_cast<PlayerIndex>(state.turnPlayer ^ i);
    const PlayerState& self = state.player(player);
    if (self.zones.played != NoCard) {
      const CardDef& card = self.card(self.zones.played);
      if (card.kind == CardKind::Evolve) {
        slots[i].order = -1;
        slots[i + 2].order = -1;
        emit(run.events, EventKind::SupportRan, player, self.zones.played, 3);
      } else {
        const std::size_t at = card.kind == CardKind::Creature ? i + 2U : i;
        slots[at] = {.script = &card.support,
                     .order = static_cast<std::int8_t>(card.support.priority),
                     .crossEffect = 0};
      }
    }
    if (self.active() != NoCard) {
      const std::uint8_t cross = self.card(self.active()).creature.crossEffect;
      slots[i + 4U] = {.script = nullptr, .order = CrossPriority[cross], .crossEffect = cross};
    }
  }
  return slots;
}

void runSlot(EffectRun run, std::size_t k, const EffectSlot& slot) {
  const auto player = static_cast<PlayerIndex>(run.state.turnPlayer ^ (k % 2));
  const Fighter& fighter = run.state.player(player).fighter;
  if (k >= 4) {
    if (fighter.attackChoice == CrossSlot) {
      applyCrossEffect(run, player, slot.crossEffect);
    }
    return;
  }
  const std::uint8_t voidBit = k < 2 ? 2U : 1U;
  const CardRef played = run.state.player(player).zones.played;
  if ((fighter.flags.voided & voidBit) != 0) {
    emit(run.events, EventKind::SupportRan, player, played, 2);
    return;
  }
  const bool ran = runSupportEffect(run, player, *slot.script);
  emit(run.events, EventKind::SupportRan, player, played, ran ? 0 : 1);
}

void heal(Fighter& fighter, const Fighter& foe, std::int32_t cap) {
  fighter.hpGain = std::min(foe.hp, foe.damageTaken);
  fighter.hp = std::min(fighter.hp + fighter.hpGain, cap);
}

void strike(EffectRun run, std::array<PlayerIndex, 2> order) {
  DuelState& state = run.state;
  Fighter& attacker = state.player(order[0]).fighter;
  Fighter& defender = state.player(order[1]).fighter;
  if (attacker.flags.crash) {
    if (defender.flags.counter) {
      defender.attackDamage[defender.usedAttack] = attacker.hp;
    } else {
      attacker.attackDamage[CrossSlot] = attacker.hp;
    }
    attacker.hp = CrashHp;
  }
  defender.damageTaken = attacker.attackDamage[attacker.usedAttack];
  emit(run.events, EventKind::Strike, order[0], NoCard, defender.damageTaken);
  if (attacker.flags.eatUp) {
    heal(attacker, defender, state.rules.statCap);
  }
  defender.hp -= defender.damageTaken;
  if (defender.hp <= 0) {
    defender.hp = 0;
    return;
  }
  if (defender.flags.crash) {
    if (!defender.flags.counter) {
      defender.attackDamage[CrossSlot] = defender.hp;
    }
    if (defender.attackDamage[CrossSlot] != 0) {
      defender.hp = CrashHp;
    }
  }
  attacker.damageTaken = defender.attackDamage[defender.usedAttack];
  emit(run.events, EventKind::Strike, order[1], NoCard, attacker.damageTaken);
  if (defender.flags.eatUp) {
    heal(defender, attacker, state.rules.statCap);
  }
  attacker.hp = std::max(attacker.hp - attacker.damageTaken, 0);
}

// Who strikes first: the turn player, unless only the other one has First Attack; a counter turns
// the order round and takes the attack over.
std::array<PlayerIndex, 2> strikeOrder(DuelState& state) {
  std::array<PlayerIndex, 2> order{state.turnPlayer,
                                   static_cast<PlayerIndex>(state.turnPlayer ^ 1U)};
  const auto fighter = [&](std::size_t i) -> Fighter& { return state.player(order[i]).fighter; };
  if (fighter(1).flags.firstAttack) {
    if (!fighter(0).flags.firstAttack) {
      std::swap(order[0], order[1]);
    } else {
      fighter(0).flags.firstAttack = false;
      fighter(1).flags.firstAttack = false;
    }
  }
  if (fighter(0).flags.counter) {
    if (!fighter(1).flags.counter) {
      fighter(0).flags.countered = true;
      fighter(0).flags.firstAttack = false;
      std::swap(order[0], order[1]);
    } else {
      fighter(0).flags.countered = false;
      fighter(1).flags.countered = false;
      fighter(0).attackDamage = {};
      fighter(1).attackDamage = {};
    }
  }
  if (fighter(1).flags.counter) {
    fighter(1).attackDamage[fighter(1).usedAttack] = fighter(0).attackDamage[fighter(0).usedAttack];
    fighter(0).attackDamage = {};
  }
  return order;
}

} // namespace

void applyCrossEffect(EffectRun run, std::uint8_t self, std::uint8_t crossEffect) {
  Fighter& own = run.state.player(self).fighter;
  Fighter& foe = run.state.player(self ^ 1U).fighter;
  const auto effect = static_cast<CrossEffect>(crossEffect);
  emit(run.events, EventKind::CrossEffect, self, NoCard, crossEffect);
  switch (effect) {
  case CrossEffect::FirstAttack:
    own.flags.firstAttack = true;
    break;
  case CrossEffect::ZeroCircle:
  case CrossEffect::ZeroTriangle:
  case CrossEffect::ZeroCross:
    foe.attackDamage[crossEffect - 2U] = 0;
    foe.shownAttacks[crossEffect - 2U] = 0;
    break;
  case CrossEffect::CounterCircle:
  case CrossEffect::CounterTriangle:
  case CrossEffect::CounterCross:
    if (foe.usedAttack == crossEffect - 5U) {
      own.flags.counter = true;
      foe.flags.counter = false;
    }
    break;
  case CrossEffect::Crash:
    own.flags.crash = true;
    break;
  case CrossEffect::EatUp:
    own.flags.eatUp = true;
    break;
  case CrossEffect::VoidSupport:
    foe.flags.voided |= 1U;
    break;
  case CrossEffect::None:
    break;
  default:
    if (crossEffect - 11U == foe.specialty) {
      const std::int32_t value = std::min(own.attackDamage[CrossSlot] * 3, run.state.rules.statCap);
      own.attackDamage[CrossSlot] = value;
      own.shownAttacks[CrossSlot] = value;
      own.flags.tripled = true;
    }
    break;
  }
}

void resolveBattle(EffectRun run) {
  DuelState& state = run.state;
  for (PlayerState& player : state.players) {
    resetForBattle(player.fighter);
  }
  const std::array<EffectSlot, SlotCount> slots = fillSlots(run);
  for (std::int8_t order = TopPriority; order > 0; --order) {
    for (std::size_t k = 0; k < SlotCount; ++k) {
      if (slots[k].order == order) {
        runSlot(run, k, slots[k]);
      }
    }
  }
  const std::array<PlayerIndex, 2> order = strikeOrder(state);
  for (PlayerState& player : state.players) {
    player.fighter.hp = player.fighter.hpBeforeBattle;
  }
  strike(run, order);
  for (PlayerState& player : state.players) {
    player.fighter.hpAfterBattle = player.fighter.hp;
    player.fighter.hp = player.fighter.hpBeforeBattle;
  }
}

} // namespace dwe::game::card_duel
