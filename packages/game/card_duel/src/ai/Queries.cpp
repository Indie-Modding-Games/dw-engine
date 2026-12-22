#include "Queries.hpp"

#include <algorithm>

#include "../rules/Zones.hpp"

namespace dwe::game::card_duel::ai {

const CreatureStats* creatureAt(const PlayerState& player, CardRef card) {
  if (card < 0 || player.card(card).kind != CardKind::Creature) {
    return nullptr;
  }
  return &player.card(card).creature;
}

bool isEvolveCard(const PlayerState& player, CardRef card) {
  return card >= 0 && player.card(card).kind == CardKind::Evolve;
}

std::int32_t levelOf(const CreatureStats& stats) {
  return static_cast<std::int32_t>(stats.level);
}

std::int32_t activeLevel(const PlayerState& player) {
  const CardRef active = player.active();
  return active == NoCard ? -1 : levelOf(player.card(active).creature);
}

std::int32_t nextLevel(std::int32_t level) {
  return (level == 0 ? 1 : level) + 1;
}

std::int32_t points(const AiContext& ctx) {
  return pointTotal(ctx.state, ctx.self);
}

std::int32_t winsLeft(const AiContext& ctx) {
  return ctx.state.rules.winsNeeded - ctx.me().wins;
}

std::int32_t supportCount(const PlayerState& player, CardRef card) {
  return static_cast<std::int32_t>(player.card(card).support.actions.size());
}

std::int32_t handCreatures(const PlayerState& player) {
  return countCreatures(player, player.zones.hand, [](const CreatureStats&) { return true; });
}

std::int32_t handCreaturesOfLevel(const PlayerState& player, std::int32_t level) {
  return countCreatures(player, player.zones.hand,
                        [&](const CreatureStats& stats) { return levelOf(stats) == level; });
}

std::int32_t deckCreaturesOf(const PlayerState& player, std::int32_t specialty,
                             std::int32_t level) {
  return countCreatures(player, player.zones.deck, [&](const CreatureStats& stats) {
    return stats.specialty == specialty && levelOf(stats) == level;
  });
}

bool evolveCardInHand(const PlayerState& player, EvolveEffect effect) {
  return std::ranges::any_of(player.zones.hand.slots(), [&](CardRef card) {
    return isEvolveCard(player, card) && player.card(card).evolve == effect;
  });
}

std::int32_t strongerInHand(const PlayerState& player) {
  const std::int32_t level = activeLevel(player);
  return countCreatures(player, player.zones.hand, [&](const CreatureStats& stats) {
    return levelOf(stats) == level && stats.hp > player.fighter.hp;
  });
}

bool listed(std::span<const CardId> ids, const PlayerState& player, CardRef card) {
  return card >= 0 && std::ranges::find(ids, player.card(card).id) != ids.end();
}

bool listedInHand(std::span<const CardId> ids, const PlayerState& player) {
  return std::ranges::any_of(player.zones.hand.slots(),
                             [&](CardRef card) { return listed(ids, player, card); });
}

bool isPileEffect(const AiCardLists& lists, const PlayerState& player, CardRef card) {
  if (!listed(lists.pileEffect, player, card)) {
    return false;
  }
  const CardId id = player.card(card).id;
  const auto rule = std::ranges::find_if(lists.pileEffectMinDiscard,
                                         [&](const auto& entry) { return entry.first == id; });
  return rule == lists.pileEffectMinDiscard.end() ||
         static_cast<std::int32_t>(player.zones.discard.count()) >= rule->second;
}

} // namespace dwe::game::card_duel::ai
