#include <CardDuelAi.hpp>

#include <algorithm>
#include <iterator>
#include <vector>

#include "../rules/Turn.hpp"
#include "Decisions.hpp"

namespace dwe::game::card_duel {

namespace {

Move cardMove(MoveKind kind, std::uint8_t player, CardRef card) {
  if (card == NoCard) {
    return {.kind = MoveKind::Skip, .player = player, .index = NoCard};
  }
  if (card == ai::DeckTop) {
    return {.kind = MoveKind::SupportFromDeck, .player = player, .index = NoCard};
  }
  return {.kind = kind, .player = player, .index = card};
}

// A random legal move, never taking an evolve card back (that only loops).
Move randomMove(const std::vector<Move>& legal, ruleset::Random& random) {
  std::vector<Move> moves;
  std::ranges::copy_if(legal, std::back_inserter(moves),
                       [](const Move& m) { return m.kind != MoveKind::CancelEvolveCard; });
  return moves[static_cast<std::size_t>(random.below(static_cast<std::int32_t>(moves.size())))];
}

// A move the rules refuse becomes a skip; without one, the first legal move (the first creature
// in hand when the place style leaves the choice to the duel).
Move fallback(const std::vector<Move>& legal) {
  const auto skip =
      std::ranges::find_if(legal, [](const Move& m) { return m.kind == MoveKind::Skip; });
  return skip != legal.end() ? *skip : legal.front();
}

} // namespace

DuelAi::DuelAi(const AiCardLists& lists, std::uint64_t seed, AiSkill skill)
    : lists_(&lists), random_(seed), skill_(skill) {}

const EvolvePlan& DuelAi::planFor(const DuelState& state, std::uint8_t player) {
  const std::pair<std::uint32_t, std::uint8_t> key{state.turn, player};
  if (planKey_ != key) {
    plan_ = ai::makePlan({.state = state, .self = player, .lists = *lists_, .random = random_});
    planKey_ = key;
  }
  return plan_;
}

Move DuelAi::computed(const DuelState& state, std::uint8_t player) {
  const ai::AiContext ctx{.state = state, .self = player, .lists = *lists_, .random = random_};
  switch (state.phase) {
  case Phase::Redraw:
    return {.kind = ai::decideRedraw(ctx) ? MoveKind::Redraw : MoveKind::KeepHand,
            .player = player,
            .index = NoCard};
  case Phase::Place:
    return cardMove(MoveKind::Place, player, ai::choosePlace(ctx));
  case Phase::ChargePoints:
    return cardMove(MoveKind::ChargePoints, player,
                    ai::choosePointsCard(ctx, planFor(state, player)));
  case Phase::PlayEvolveCard:
    return cardMove(MoveKind::PlayEvolveCard, player, ai::chooseEvolveCard(planFor(state, player)));
  case Phase::EvolveTarget:
  case Phase::Evolve:
    return cardMove(MoveKind::Evolve, player, ai::chooseEvolveTarget(ctx, planFor(state, player)));
  case Phase::Attack: {
    const auto forecast = ai::forecastBattles(state, player);
    const std::uint8_t attack =
        forecast ? ai::chooseAttack(ctx, *forecast)
                 : static_cast<std::uint8_t>(random_.below(static_cast<std::int32_t>(AttackCount)));
    return {.kind = MoveKind::Attack, .player = player, .index = static_cast<std::int8_t>(attack)};
  }
  case Phase::DefenderSupport:
  case Phase::AttackerSupport: {
    const auto forecast = ai::forecastBattles(state, player);
    return cardMove(MoveKind::Support, player,
                    forecast ? ai::chooseSupport(ctx, *forecast) : NoCard);
  }
  case Phase::Over:
    break;
  }
  return {.kind = MoveKind::Skip, .player = player, .index = NoCard};
}

Move DuelAi::decide(const DuelState& state) {
  const std::uint8_t player = pendingPlayer(state);
  const std::vector<Move> legal = legalMovesOf(state);
  if (legal.empty()) {
    return {.kind = MoveKind::Skip, .player = player, .index = NoCard};
  }
  if (skill_.mistakePercent != 0 && random_.chance(skill_.mistakePercent)) {
    return randomMove(legal, random_);
  }
  const Move wanted = computed(state, player);
  return std::ranges::find(legal, wanted) != legal.end() ? wanted : fallback(legal);
}

} // namespace dwe::game::card_duel
