#include "Decisions.hpp"

namespace dwe::game::card_duel::ai {

namespace {

constexpr std::int32_t PointsPerLevel = 20;
constexpr std::int32_t RedrawOneIn = 3;

// The redraw style: 0 and 1 redraw while the deck still holds enough cards for the wins left,
// 2 redraws one time in three.
bool styleRedraw(const AiContext& ctx, std::int32_t cards, bool otherStyles) {
  switch (ctx.me().style.redraw) {
  case 0:
    return cards >= winsLeft(ctx) * 3;
  case 1:
    return cards >= winsLeft(ctx) * 4;
  case 2:
    return ctx.random.below(RedrawOneIn) == 0;
  default:
    return otherStyles;
  }
}

bool deckHasEvolveLine(const PlayerState& self) {
  for (std::int32_t specialty = 0; specialty < static_cast<std::int32_t>(SpecialtyCount);
       ++specialty) {
    if (deckCreaturesOf(self, specialty, SecondLevel) != 0 &&
        deckCreaturesOf(self, specialty, ThirdLevel) != 0) {
      return true;
    }
  }
  return false;
}

// With no active creature: whether the evolve card of `effect` in hand is a reason to keep it.
bool keepsHandToPlace(const AiContext& ctx, EvolveEffect effect) {
  const PlayerState& self = ctx.me();
  switch (effect) {
  case EvolveEffect::PlusPoints:
    return points(ctx) >= PointsPerLevel && handCreaturesOfLevel(self, SecondLevel) != 0;
  case EvolveEffect::Free:
    return deckHasEvolveLine(self);
  case EvolveEffect::SameLevel:
    for (std::int32_t level = SecondLevel; level <= ThirdLevel; ++level) {
      if (points(ctx) >= level * PointsPerLevel && handCreaturesOfLevel(self, level) >= 2) {
        return true;
      }
    }
    return false;
  case EvolveEffect::Always:
    return true;
  default:
    return false;
  }
}

// With an active creature (the original only checks the first six effects).
bool keepsHandToEvolve(const AiContext& ctx, EvolveEffect effect) {
  const PlayerState& self = ctx.me();
  const std::int32_t level = activeLevel(self);
  switch (effect) {
  case EvolveEffect::PlusPoints:
    return handCreaturesOfLevel(self, nextLevel(level)) != 0;
  case EvolveEffect::SkipLevel:
    return level == 0 && handCreaturesOfLevel(self, ThirdLevel) != 0;
  case EvolveEffect::Free:
    return self.fighter.statPenalty == 0 &&
           deckCreaturesOf(self, self.fighter.specialty, nextLevel(level)) != 0;
  case EvolveEffect::SameLevel:
    return strongerInHand(self) != 0;
  case EvolveEffect::Always:
    return true;
  default:
    return false;
  }
}

bool redrawToPlace(const AiContext& ctx, std::int32_t cards) {
  const PlayerState& self = ctx.me();
  if (handCreatures(self) == 0) {
    return true;
  }
  if (handCreaturesOfLevel(self, 0) != 0) {
    return false;
  }
  for (std::uint8_t i = 0; i < EvolveEffectCount && handCreatures(self) >= 2; ++i) {
    const auto effect = static_cast<EvolveEffect>(i);
    if (evolveCardInHand(self, effect) && keepsHandToPlace(ctx, effect)) {
      return false;
    }
  }
  const bool deckHasFirstLevel = countCreatures(self, self.zones.deck, [](const CreatureStats& s) {
                                   return s.level == Level::First;
                                 }) != 0;
  return deckHasFirstLevel && styleRedraw(ctx, cards, false);
}

// The original also runs the battle look-ahead before the last check, but its answer can never
// stop the redraw there, so it is left out.
bool redrawToEvolve(const AiContext& ctx, std::int32_t cards) {
  const PlayerState& self = ctx.me();
  constexpr std::uint8_t CheckedEffects = 6;
  for (std::uint8_t i = 0; i < CheckedEffects && handCreatures(self) != 0; ++i) {
    const auto effect = static_cast<EvolveEffect>(i);
    if (evolveCardInHand(self, effect) && keepsHandToEvolve(ctx, effect)) {
      return false;
    }
  }
  const PlayerState& foe = ctx.foe();
  const bool foeVoids = listedInHand(ctx.lists.voiding, foe) && foe.active() != NoCard &&
                        foe.card(foe.active()).creature.crossEffect ==
                            static_cast<std::uint8_t>(CrossEffect::VoidSupport);
  if (foe.wins + 1 != ctx.state.rules.winsNeeded ||
      (listedInHand(ctx.lists.recovery, self) && !foeVoids)) {
    return false;
  }
  EvolvePlan plan;
  if (planEvolves(ctx, plan) == SlotPlan::Ready) {
    return false;
  }
  return styleRedraw(ctx, cards, true);
}

} // namespace

bool decideRedraw(const AiContext& ctx) {
  const auto cards = static_cast<std::int32_t>(ctx.me().zones.deck.count());
  if (cards == 0) {
    return false;
  }
  return ctx.me().active() == NoCard ? redrawToPlace(ctx, cards) : redrawToEvolve(ctx, cards);
}

} // namespace dwe::game::card_duel::ai
