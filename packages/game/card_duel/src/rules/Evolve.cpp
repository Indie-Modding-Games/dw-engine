#include "Evolve.hpp"

#include "Zones.hpp"

namespace dwe::game::card_duel {

namespace {

struct EvolveCheck {
  std::int32_t level;
  std::int32_t cardLevel;
  bool sameSpecialty;
  bool affordable;
  std::int32_t points;
  std::int32_t cost;
};

std::int32_t nextLevel(std::int32_t level) {
  return (level == 0 ? 1 : level) + 1;
}

bool withEvolveCard(const DuelState& state, std::uint8_t player, EvolveEffect effect,
                    const EvolveCheck& c) {
  const std::int32_t armor = static_cast<std::int32_t>(Level::Armor);
  switch (effect) {
  case EvolveEffect::PlusPoints:
    return c.level != armor && c.cardLevel == nextLevel(c.level) &&
           c.points + PlusPointsBonus >= c.cost;
  case EvolveEffect::SkipLevel:
    return c.level == 0 && c.sameSpecialty &&
           c.cardLevel == static_cast<std::int32_t>(Level::Third) && c.affordable;
  case EvolveEffect::Free:
    return c.level != armor && state.player(player).fighter.statPenalty == 0 && c.sameSpecialty &&
           c.cardLevel == nextLevel(c.level);
  case EvolveEffect::SameLevel:
    return c.cardLevel == c.level && c.affordable;
  case EvolveEffect::Devolve:
    return c.level != armor && state.player(player).zones.stack.emptyCount() < 2;
  case EvolveEffect::Always:
    return true;
  case EvolveEffect::ArmorUp:
    return c.level == armor && c.cardLevel >= static_cast<std::int32_t>(Level::Second) &&
           c.sameSpecialty && c.affordable;
  case EvolveEffect::ArmorDown:
    return c.level == armor;
  }
  return false;
}

} // namespace

const CardDef* playedEvolveCard(const DuelState& state, std::uint8_t player) {
  const PlayerState& self = state.player(player);
  if (self.zones.played == NoCard) {
    return nullptr;
  }
  const CardDef& card = self.card(self.zones.played);
  return card.kind == CardKind::Evolve ? &card : nullptr;
}

bool canEvolveInto(const DuelState& state, std::uint8_t player, CardRef card) {
  const PlayerState& self = state.player(player);
  if (card == NoCard || self.active() == NoCard || self.card(card).kind != CardKind::Creature) {
    return false;
  }
  const CreatureStats& target = self.card(card).creature;
  const std::int32_t points = pointTotal(state, player);
  const EvolveCheck check{.level =
                              static_cast<std::int32_t>(self.card(self.active()).creature.level),
                          .cardLevel = static_cast<std::int32_t>(target.level),
                          .sameSpecialty = target.specialty == self.fighter.specialty,
                          .affordable = points >= target.evolveCost,
                          .points = points,
                          .cost = target.evolveCost};
  const CardDef* evolveCard = playedEvolveCard(state, player);
  if (self.zones.played != NoCard) {
    return evolveCard != nullptr && withEvolveCard(state, player, evolveCard->evolve, check);
  }
  return check.level != static_cast<std::int32_t>(Level::Armor) && check.sameSpecialty &&
         check.cardLevel == nextLevel(check.level) && check.affordable;
}

bool canEvolveAtAll(const DuelState& state, std::uint8_t player) {
  const PlayerState& self = state.player(player);
  if (const CardDef* evolveCard = playedEvolveCard(state, player)) {
    if (evolveCard->evolve == EvolveEffect::Devolve && self.zones.stack.emptyCount() < 2) {
      return true;
    }
    if (evolveCard->evolve == EvolveEffect::ArmorDown && self.active() != NoCard &&
        self.card(self.active()).creature.level == Level::Armor) {
      return true;
    }
  }
  for (const CardRef card : self.zones.hand.slots()) {
    if (canEvolveInto(state, player, card)) {
      return true;
    }
  }
  return false;
}

} // namespace dwe::game::card_duel
