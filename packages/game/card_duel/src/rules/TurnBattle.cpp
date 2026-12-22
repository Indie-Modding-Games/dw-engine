#include <CardDuelEffects.hpp>

#include "Turn.hpp"
#include "Zones.hpp"

namespace dwe::game::card_duel {

namespace {

PlayerIndex opponent(const DuelState& state) {
  return static_cast<PlayerIndex>(state.turnPlayer ^ 1U);
}

void endTurn(DuelState& state, DuelEvents* events) {
  for (std::uint8_t i = 0; i < 2; ++i) {
    PlayerState& player = state.player(i);
    player.fighter.shownAttacks = player.fighter.baseAttacks;
    discardPlayed(state, i, events);
  }
  emit(events, EventKind::TurnEnded, me(state));
  state.turnPlayer = opponent(state);
  beginTurn(state, events);
}

// KAW_checkKnockout: a creature at 0 HP gives its foe a win; it comes back with the revive HP when
// that win does not end the duel, else its whole stack goes to the discard pile.
bool knockedOut(DuelState& state, PlayerIndex player, DuelEvents* events) {
  PlayerState& self = state.player(player);
  if (self.fighter.hp != 0) {
    return false;
  }
  const auto foe = static_cast<PlayerIndex>(player ^ 1U);
  PlayerState& winner = state.player(foe);
  ++winner.wins;
  state.winner = static_cast<std::int8_t>(foe);
  emit(events, EventKind::Knockout, player, self.active(), winner.wins);
  if (self.fighter.flags.revive && winner.wins != state.rules.winsNeeded) {
    self.fighter.hp = self.fighter.reviveHp;
    emit(events, EventKind::Revived, player, self.active(), self.fighter.hp);
  } else {
    discardStack(state, player, events);
  }
  return true;
}

bool outOfCreatures(const PlayerState& player) {
  return player.active() == NoCard && !player.handHas(CardKind::Creature) &&
         player.zones.deck.count() == 0;
}

void fight(DuelState& state, DuelEvents* events) {
  resolveBattle({.state = state, .events = events, .quiet = false});
  for (std::uint8_t i = 0; i < 2; ++i) {
    Fighter& fighter = state.player(i).fighter;
    fighter.hp = fighter.hpAfterBattle;
    emit(events, EventKind::HpSet, i, NoCard, fighter.hp);
  }
  if (!knockedOut(state, me(state), events) && !knockedOut(state, opponent(state), events)) {
    endTurn(state, events);
    return;
  }
  const auto winner = static_cast<PlayerIndex>(state.winner);
  if (state.player(winner).wins >= state.rules.winsNeeded) {
    endDuel(state, winner, DuelEndReason::Wins, events);
  } else if (outOfCreatures(state.player(winner ^ 1U))) {
    endDuel(state, winner, DuelEndReason::NoCreatures, events);
  } else {
    endTurn(state, events);
  }
}

void putSupport(DuelState& state, const Move& move) {
  if (move.kind == MoveKind::Support) {
    playFromHand(state, move.player, move.index);
  } else if (move.kind == MoveKind::SupportFromDeck) {
    playDeckTop(state, move.player);
  }
}

bool canSupport(const PlayerState& player) {
  return player.zones.hand.count() != 0 || player.zones.deck.count() != 0;
}

void useChosenAttacks(DuelState& state) {
  for (PlayerState& each : state.players) {
    each.fighter.usedAttack = each.fighter.attackChoice;
  }
}

} // namespace

DuelState battleScene(DuelState before, const Move& move) {
  if (move.kind == MoveKind::Attack) {
    before.player(move.player).fighter.attackChoice = static_cast<std::uint8_t>(move.index);
    useChosenAttacks(before);
  } else {
    putSupport(before, move);
  }
  resolveBattle({.state = before, .events = nullptr, .quiet = false});
  return before;
}

void beginBattle(DuelState& state, DuelEvents* events) {
  state.player(me(state)).fighter.hasBattled = true;
  if (state.player(opponent(state)).active() == NoCard) {
    endTurn(state, events);
    return;
  }
  state.phase = Phase::Attack;
}

void chooseAttack(DuelState& state, std::uint8_t player, std::uint8_t attack, DuelEvents* events) {
  state.player(player).fighter.attackChoice = attack;
  emit(events, EventKind::AttackChosen, player, NoCard, attack);
  for (const PlayerState& each : state.players) {
    if (each.fighter.attackChoice == NoAttack) {
      return;
    }
  }
  useChosenAttacks(state);
  offerSupport(state, true, events);
}

void offerSupport(DuelState& state, bool defender, DuelEvents* events) {
  const PlayerIndex player = defender ? opponent(state) : me(state);
  if (canSupport(state.player(player))) {
    state.phase = defender ? Phase::DefenderSupport : Phase::AttackerSupport;
    return;
  }
  if (defender) {
    offerSupport(state, false, events);
  } else {
    fight(state, events);
  }
}

void playSupport(DuelState& state, const Move& move, DuelEvents* events) {
  putSupport(state, move);
  if (move.kind != MoveKind::Skip) {
    emit(events, EventKind::SupportPlayed, move.player, state.player(move.player).zones.played,
         move.kind == MoveKind::SupportFromDeck ? 1 : 0);
  }
  if (state.phase == Phase::DefenderSupport) {
    offerSupport(state, false, events);
  } else {
    fight(state, events);
  }
}

} // namespace dwe::game::card_duel
