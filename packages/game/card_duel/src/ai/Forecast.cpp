#include "Forecast.hpp"

#include <CardDuelEffects.hpp>

namespace dwe::game::card_duel::ai {

namespace {

struct Pairing {
  std::uint8_t self;
  std::uint8_t attack;
  std::size_t ownSlot;
  std::size_t foeSlot;
  std::uint8_t foeAttack;
};

ForecastHp battle(DuelState& scratch, const DuelState& state, const Pairing& p) {
  const auto foe = static_cast<std::uint8_t>(p.self ^ 1U);
  for (std::size_t i = 0; i < 2; ++i) {
    scratch.players[i].fighter = state.players[i].fighter;
  }
  scratch.supportRegister = state.supportRegister;
  scratch.player(p.self).fighter.usedAttack = p.attack;
  scratch.player(foe).fighter.usedAttack = p.foeAttack;
  scratch.player(p.self).zones.played = slotCard(state.player(p.self), p.ownSlot);
  scratch.player(foe).zones.played = slotCard(state.player(foe), p.foeSlot);
  resolveBattle({.state = scratch, .events = nullptr, .quiet = true});
  return {.own = scratch.player(p.self).fighter.hpAfterBattle,
          .foe = scratch.player(foe).fighter.hpAfterBattle};
}

void record(AttackForecast& out, ForecastHp hp) {
  out.totalOwn += hp.own;
  out.totalFoe += hp.foe;
  if (hp.foe <= 0) {
    return;
  }
  if (hp.own <= 0) {
    out.outlook = Outlook::CanLose;
  } else if (out.outlook == Outlook::AlwaysWins) {
    out.outlook = Outlook::Safe;
  }
}

void forecastCard(DuelState& scratch, const DuelState& state, Pairing p, AttackForecast& out) {
  const PlayerState& foe = state.player(p.self ^ 1U);
  for (p.foeSlot = 0; p.foeSlot < ForecastSlots; ++p.foeSlot) {
    if (!forecastSlot(foe, p.foeSlot)) {
      continue;
    }
    for (p.foeAttack = 0; p.foeAttack < AttackCount; ++p.foeAttack) {
      const ForecastHp hp = battle(scratch, state, p);
      out.hp[p.ownSlot][p.foeSlot][p.foeAttack] = hp;
      record(out, hp);
    }
  }
}

} // namespace

CardRef slotCard(const PlayerState& player, std::size_t slot) {
  return slot == PlayedSlot ? player.zones.played : player.zones.hand.at(slot);
}

bool forecastSlot(const PlayerState& player, std::size_t slot) {
  if (slot == PlayedSlot) {
    return true;
  }
  const CardRef card = player.zones.hand.at(slot);
  return card != NoCard && player.card(card).kind != CardKind::Evolve;
}

std::optional<BattleForecast> forecastBattles(const DuelState& state, std::uint8_t self) {
  if (state.player(0).active() == NoCard || state.player(1).active() == NoCard) {
    return std::nullopt;
  }
  BattleForecast forecast{};
  DuelState scratch = state;
  const std::uint8_t chosen = state.player(self).fighter.attackChoice;
  for (std::uint8_t attack = 0; attack < AttackCount; ++attack) {
    if (chosen != NoAttack && chosen != attack) {
      continue;
    }
    for (std::size_t slot = 0; slot < ForecastSlots; ++slot) {
      if (forecastSlot(state.player(self), slot)) {
        forecastCard(
            scratch, state,
            {.self = self, .attack = attack, .ownSlot = slot, .foeSlot = 0, .foeAttack = 0},
            forecast[attack]);
      }
    }
  }
  return forecast;
}

} // namespace dwe::game::card_duel::ai
