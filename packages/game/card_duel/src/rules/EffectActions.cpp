#include <CardDuelEffects.hpp>

#include <algorithm>
#include <vector>

#include "Zones.hpp"

namespace dwe::game::card_duel {

namespace {

constexpr std::int32_t SpecialtyMask = 7;
constexpr std::uint8_t AttackMask = 3;

struct ActionTarget {
  EffectRun run;
  PlayerIndex self;
  PlayerIndex target;
};

CardRef randomHandCard(DuelState& state, PlayerIndex player) {
  std::vector<CardRef> cards;
  for (const CardRef card : state.player(player).zones.hand.slots()) {
    if (card != NoCard) {
      cards.push_back(card);
    }
  }
  return cards[static_cast<std::size_t>(
      state.random.below(static_cast<std::int32_t>(cards.size())))];
}

// Moves up to `value` random hand cards to the discard pile or the deck.
void moveRandomHand(const ActionTarget& at, std::int32_t value, bool toDeck) {
  PlayerZones& zones = at.run.state.player(at.target).zones;
  for (std::int32_t i = 0; i < value && zones.hand.count() != 0; ++i) {
    const CardRef card = randomHandCard(at.run.state, at.target);
    zones.hand.remove(card);
    (toDeck ? zones.deck : zones.discard).putOnTop(card);
    emit(at.run.events, toDeck ? EventKind::CardToDeck : EventKind::CardDiscarded, at.target, card);
  }
}

bool discardSupportCards(const ActionTarget& at) {
  PlayerState& player = at.run.state.player(at.target);
  bool any = false;
  for (std::size_t slot = 0; slot < HandSize; ++slot) {
    const CardRef card = player.zones.hand.at(slot);
    if (card != NoCard && player.card(card).kind != CardKind::Creature) {
      player.zones.hand.remove(card);
      player.zones.discard.putOnTop(card);
      emit(at.run.events, EventKind::CardDiscarded, at.target, card);
      any = true;
    }
  }
  return any;
}

// Moves up to `value` cards from the top of one row to the top of another.
void moveTops(const ActionTarget& at, CardRow& from, CardRow& to, std::int32_t value,
              EventKind kind) {
  for (std::int32_t i = 0; i < value; ++i) {
    const CardRef card = from.top();
    if (card == NoCard) {
      break;
    }
    to.putOnTop(card);
    from.remove(card);
    emit(at.run.events, kind, at.target, card);
  }
}

void drawCards(const ActionTarget& at, std::int32_t value) {
  for (std::int32_t i = 0; i < value; ++i) {
    if (drawToHand(at.run.state, at.target, at.run.events) == NoCard) {
      break;
    }
  }
}

bool drawPartner(const ActionTarget& at) {
  PlayerZones& zones = at.run.state.player(at.target).zones;
  if (zones.deck.count() == 0 || zones.hand.emptyCount() == 0) {
    return true;
  }
  const CardRef card = takePartnerCard(at.run.state, at.target);
  if (card == NoCard) {
    return false;
  }
  zones.hand.addToFirstFree(card);
  emit(at.run.events, EventKind::CardToHand, at.target, card);
  return true;
}

// The actions that only change the battle registers; false when the kind is not one of them.
bool applyRegisterAction(const ActionTarget& at, ActionKind kind, std::int32_t value,
                         std::size_t slot) {
  DuelState& state = at.run.state;
  Fighter& target = state.player(at.target).fighter;
  switch (kind) {
  case ActionKind::SetOwnSpecialty:
  case ActionKind::SetFoeSpecialty:
    target.specialty = static_cast<std::uint8_t>((value % 5) & SpecialtyMask);
    return true;
  case ActionKind::SetOwnHp:
  case ActionKind::SetFoeHp:
    target.hpBeforeBattle = value;
    target.hp = value;
    return true;
  case ActionKind::SetOwnCircle:
  case ActionKind::SetFoeCircle:
  case ActionKind::SetOwnTriangle:
  case ActionKind::SetFoeTriangle:
  case ActionKind::SetOwnCross:
  case ActionKind::SetFoeCross:
    slot = (static_cast<std::size_t>(kind) - 4) / 2;
    [[fallthrough]];
  case ActionKind::SetOwnAttacks:
  case ActionKind::SetFoeAttacks:
    target.attackDamage[slot] = value;
    target.shownAttacks[slot] = value;
    return true;
  case ActionKind::ForceOwnAttack:
  case ActionKind::ForceFoeAttack:
    target.usedAttack = static_cast<std::uint8_t>(value) & AttackMask;
    if (!at.run.quiet) {
      target.attackChoice = target.usedAttack;
    }
    return true;
  case ActionKind::SetRegister:
    state.supportRegister = value;
    return true;
  default:
    return false;
  }
}

bool applyFlagAction(const ActionTarget& at, ActionKind kind, std::int32_t value) {
  DuelState& state = at.run.state;
  Fighter& self = state.player(at.self).fighter;
  Fighter& foe = state.player(at.self ^ 1U).fighter;
  switch (kind) {
  case ActionKind::VoidFoeCreatureSupport:
    foe.flags.voided |= 1U;
    return true;
  case ActionKind::VoidFoeSupport:
    foe.flags.voided = 3;
    return true;
  case ActionKind::ShiftFoeAttack:
    foe.usedAttack = static_cast<std::uint8_t>((foe.usedAttack + 1) % AttackCount);
    if (!at.run.quiet) {
      foe.attackChoice = foe.usedAttack;
    }
    return true;
  case ActionKind::Revive:
    self.flags.revive = true;
    self.reviveHp = value;
    return true;
  case ActionKind::EatUp:
    self.flags.eatUp = true;
    return true;
  case ActionKind::Counter:
    self.flags.counter = true;
    foe.flags.counter = false;
    return true;
  case ActionKind::FirstAttack:
    self.flags.firstAttack = true;
    return true;
  default:
    return false;
  }
}

// The actions that move cards; the quiet run skips them, as the disc's does.
bool applyCardAction(const ActionTarget& at, ActionKind kind, std::int32_t value) {
  PlayerZones& zones = at.run.state.player(at.target).zones;
  switch (kind) {
  case ActionKind::DiscardOwnHand:
  case ActionKind::DiscardFoeHand:
    moveRandomHand(at, value, false);
    return true;
  case ActionKind::DiscardOwnSupportCards:
  case ActionKind::DiscardFoeSupportCards:
    return discardSupportCards(at);
  case ActionKind::ReturnOwnHand:
  case ActionKind::ReturnFoeHand:
    moveRandomHand(at, value, true);
    return true;
  case ActionKind::MillOwnDeck:
  case ActionKind::MillFoeDeck:
    moveTops(at, zones.deck, zones.discard, value, EventKind::CardDiscarded);
    return true;
  case ActionKind::RecoverOwnDiscard:
  case ActionKind::RecoverFoeDiscard:
    moveTops(at, zones.discard, zones.deck, value, EventKind::CardToDeck);
    return true;
  case ActionKind::DiscardOwnPoints:
  case ActionKind::DiscardFoePoints:
    moveTops(at, zones.points, zones.discard, value, EventKind::PointsDiscarded);
    return true;
  case ActionKind::ShuffleOwnDeck:
  case ActionKind::ShuffleFoeDeck:
    zones.deck.shuffle(at.run.state.rules.effectShufflePasses, at.run.state.random);
    emit(at.run.events, EventKind::Shuffled, at.target);
    return true;
  case ActionKind::DrawPartner:
    return drawPartner(at);
  case ActionKind::DrawOwn:
  case ActionKind::DrawFoe:
    drawCards(at, value);
    return true;
  default:
    return true;
  }
}

// Every "foe" kind is odd from 1 to 37 and 43, 50; DrawPartner (46) is the card's own player.
bool targetsFoe(ActionKind kind) {
  const auto raw = static_cast<std::uint8_t>(kind);
  if (raw <= static_cast<std::uint8_t>(ActionKind::DiscardFoePoints)) {
    return raw % 2 == 1;
  }
  return kind == ActionKind::ShuffleFoeDeck || kind == ActionKind::DrawFoe;
}

} // namespace

void applySupportAction(EffectRun run, std::uint8_t self, std::uint8_t kind, std::int32_t value,
                        std::size_t slot) {
  const auto action = static_cast<ActionKind>(kind);
  const ActionTarget at{.run = run,
                        .self = self,
                        .target = static_cast<PlayerIndex>(targetsFoe(action) ? self ^ 1U : self)};
  bool done = applyRegisterAction(at, action, value, slot) || applyFlagAction(at, action, value);
  if (!done && !run.quiet) {
    done = applyCardAction(at, action, value);
  }
  if (!run.quiet && slot == 0) {
    emit(run.events, done ? EventKind::ActionApplied : EventKind::ActionFailed, self, NoCard, kind);
  }
}

} // namespace dwe::game::card_duel
