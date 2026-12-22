#include <algorithm>
#include <array>
#include <optional>

#include "Decisions.hpp"

namespace dwe::game::card_duel::ai {

namespace {

constexpr std::int32_t NoLow = 10000;
constexpr std::int32_t RandomPicks = 6;

struct CardScore {
  std::int32_t own = 0;
  std::int32_t foe = 0;
  std::int32_t kills = 0;
  std::int32_t survives = 0;
  std::int32_t dies = 0;
};

using Scores = std::array<CardScore, ForecastSlots>;
using Flag = std::int32_t CardScore::*;

void scoreBattle(CardScore& score, ForecastHp hp) {
  if (hp.own > 0) {
    ++score.survives;
  } else {
    ++score.dies;
  }
  if (hp.foe <= 0) {
    ++score.kills;
  }
  score.own += hp.own;
  score.foe += hp.foe;
}

void scoreSlot(const AiContext& ctx, const AttackForecast& attack, std::size_t slot,
               CardScore& score) {
  const bool foePlayed = ctx.foe().zones.played >= 0;
  for (std::size_t foeSlot = 0; foeSlot < ForecastSlots; ++foeSlot) {
    if ((foePlayed && foeSlot != PlayedSlot) || !forecastSlot(ctx.foe(), foeSlot)) {
      continue;
    }
    for (const ForecastHp hp : attack.hp[slot][foeSlot]) {
      scoreBattle(score, hp);
    }
  }
}

Scores scoreCards(const AiContext& ctx, const BattleForecast& forecast) {
  const std::uint8_t chosen = ctx.me().fighter.attackChoice;
  const AttackForecast& attack = forecast[chosen == NoAttack ? 0 : chosen];
  Scores scores{};
  for (std::size_t slot = 0; slot < ForecastSlots; ++slot) {
    if (forecastSlot(ctx.me(), slot)) {
      scoreSlot(ctx, attack, slot, scores[slot]);
    }
  }
  return scores;
}

// The hand card of a slot; the played slot keeps what is there, so it plays no new card.
CardRef handCard(const AiContext& ctx, std::size_t slot) {
  return slot < HandSize ? ctx.me().zones.hand.at(slot) : NoCard;
}

std::optional<std::size_t> onlyFlagged(const Scores& scores, Flag flag) {
  std::optional<std::size_t> found;
  std::int32_t count = 0;
  for (std::size_t i = 0; i < ForecastSlots; ++i) {
    if (scores[i].*flag != 0) {
      ++count;
      found = i;
    }
  }
  return count == 1 ? found : std::nullopt;
}

// Keeps the flagged slots whose `value` is the highest (or lowest) of them.
void keepExtreme(Scores& scores, Flag flag, Flag value, bool highest) {
  std::int32_t best = highest ? 0 : NoLow;
  for (const CardScore& score : scores) {
    if (score.*flag != 0 && (highest ? best < score.*value : score.*value < best)) {
      best = score.*value;
    }
  }
  for (CardScore& score : scores) {
    if (score.*flag != 0 && score.*value != best) {
      score.*flag = 0;
    }
  }
}

// Keeps the flagged slots best on `value`; the answer when a single one is left.
std::optional<CardRef> narrowTo(const AiContext& ctx, Scores& scores, Flag flag, Flag value,
                                bool highest) {
  keepExtreme(scores, flag, value, highest);
  const std::optional<std::size_t> slot = onlyFlagged(scores, flag);
  return slot ? std::optional<CardRef>{handCard(ctx, *slot)} : std::nullopt;
}

// The first flagged slot from a random start among the first `span` slots.
std::optional<std::size_t> randomFlagged(const AiContext& ctx, const Scores& scores, Flag flag,
                                         std::size_t span) {
  const auto start = static_cast<std::size_t>(ctx.random.below(static_cast<std::int32_t>(span)));
  for (std::size_t i = start; i < start + span; ++i) {
    if (scores[i % span].*flag != 0) {
      return i % span;
    }
  }
  return std::nullopt;
}

// A flagged hand card that works on the discard pile, when the foe still has a deck.
std::optional<CardRef> pileCard(const AiContext& ctx, const Scores& scores, Flag flag) {
  if (ctx.foe().zones.deck.count() == 0) {
    return std::nullopt;
  }
  for (std::size_t i = 0; i < HandSize; ++i) {
    if (scores[i].*flag != 0 && isPileEffect(ctx.lists, ctx.me(), handCard(ctx, i))) {
      return handCard(ctx, i);
    }
  }
  return std::nullopt;
}

CardRef randomPick(const AiContext& ctx) {
  const std::int32_t pick = ctx.random.below(RandomPicks) - 2;
  return pick < 0 ? static_cast<CardRef>(pick) : handCard(ctx, static_cast<std::size_t>(pick));
}

std::int32_t deckCards(const AiContext& ctx) {
  return static_cast<std::int32_t>(ctx.me().zones.deck.count());
}

CardRef pickKiller(const AiContext& ctx, Scores& scores, std::int32_t kills) {
  if (kills == 1) {
    for (std::size_t i = 0; i < HandSize; ++i) {
      if (scores[i].kills != 0) {
        return handCard(ctx, i);
      }
    }
    return NoCard;
  }
  if (const std::optional<CardRef> card = pileCard(ctx, scores, &CardScore::kills)) {
    return *card;
  }
  if (const std::optional<CardRef> card =
          narrowTo(ctx, scores, &CardScore::kills, &CardScore::own, true)) {
    return *card;
  }
  if (scores[PlayedSlot].kills != 0) {
    return NoCard;
  }
  const std::optional<std::size_t> slot =
      randomFlagged(ctx, scores, &CardScore::kills, ForecastSlots);
  return slot ? handCard(ctx, *slot) : DeckTop;
}

// Support style 0 when some card survives: the discard pile card, the card that leaves the foe
// the least HP, a random survivor when the deck runs short, else the deck's top card.
CardRef carefulSurvivor(const AiContext& ctx, Scores& scores) {
  if (const std::optional<CardRef> card = pileCard(ctx, scores, &CardScore::survives)) {
    return *card;
  }
  if (const std::optional<CardRef> card =
          narrowTo(ctx, scores, &CardScore::survives, &CardScore::foe, false)) {
    return *card;
  }
  const std::uint8_t winsNeeded = ctx.state.rules.winsNeeded;
  if (deckCards(ctx) < winsLeft(ctx) * 2 ||
      (ctx.me().wins + 1 == winsNeeded && ctx.foe().wins == 0)) {
    const std::optional<std::size_t> slot =
        randomFlagged(ctx, scores, &CardScore::survives, HandSize);
    return slot ? handCard(ctx, *slot) : NoCard;
  }
  return DeckTop;
}

// Support style 1 when some card survives; empty when it falls through to a random pick.
std::optional<CardRef> boldSurvivor(const AiContext& ctx, Scores& scores) {
  if (const std::optional<CardRef> card =
          narrowTo(ctx, scores, &CardScore::survives, &CardScore::own, true)) {
    return *card;
  }
  if (const std::optional<CardRef> card =
          narrowTo(ctx, scores, &CardScore::survives, &CardScore::foe, false)) {
    return *card;
  }
  if (ctx.foe().zones.deck.count() == 0) {
    return std::nullopt;
  }
  const PlayerState& foe = ctx.foe();
  const CardRef top = foe.zones.deck.top();
  for (std::size_t i = 0; i < HandSize; ++i) {
    if (scores[i].survives != 0 && listed(ctx.lists.voiding, ctx.me(), handCard(ctx, i))) {
      const bool worth = listed(ctx.lists.recovery, foe, top) || isPileEffect(ctx.lists, foe, top);
      return worth ? handCard(ctx, i) : NoCard;
    }
  }
  return std::nullopt;
}

CardRef pickSurvivor(const AiContext& ctx, Scores& scores) {
  switch (ctx.me().style.support) {
  case 0:
    return carefulSurvivor(ctx, scores);
  case 1:
    if (const std::optional<CardRef> card = boldSurvivor(ctx, scores)) {
      return *card;
    }
    return randomPick(ctx);
  case 2:
    return randomPick(ctx);
  default:
    return NoCard;
  }
}

// When every card dies: the least damage to take, the discard pile card, or a random one.
std::optional<CardRef> leastBadCard(const AiContext& ctx, Scores& scores) {
  const bool careful = ctx.me().style.support == 0;
  if (careful && ctx.me().wins + 1 != ctx.state.rules.winsNeeded) {
    if (const std::optional<CardRef> card = pileCard(ctx, scores, &CardScore::dies)) {
      return card;
    }
  }
  if (const std::optional<CardRef> card =
          narrowTo(ctx, scores, &CardScore::dies, &CardScore::foe, false)) {
    return *card;
  }
  if (!careful) {
    return pileCard(ctx, scores, &CardScore::dies);
  }
  if (deckCards(ctx) >= winsLeft(ctx) * 2) {
    return DeckTop;
  }
  const std::optional<std::size_t> slot =
      randomFlagged(ctx, scores, &CardScore::dies, ForecastSlots);
  return slot ? handCard(ctx, *slot) : NoCard;
}

CardRef pickLoser(const AiContext& ctx, Scores& scores) {
  switch (ctx.me().style.support) {
  case 0:
  case 1:
    if (const std::optional<CardRef> card = leastBadCard(ctx, scores)) {
      return *card;
    }
    return randomPick(ctx);
  case 2:
    return randomPick(ctx);
  default:
    return NoCard;
  }
}

} // namespace

CardRef chooseSupport(const AiContext& ctx, const BattleForecast& forecast) {
  Scores scores = scoreCards(ctx, forecast);
  std::int32_t kills = 0;
  std::int32_t survives = 0;
  for (const CardScore& score : scores) {
    kills += score.kills;
    survives += score.survives;
  }
  if (kills != 0) {
    return pickKiller(ctx, scores, kills);
  }
  return survives != 0 ? pickSurvivor(ctx, scores) : pickLoser(ctx, scores);
}

} // namespace dwe::game::card_duel::ai
