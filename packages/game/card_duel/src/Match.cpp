#include <CardDuelMatch.hpp>
#include <CoreMessage.hpp>

#include <algorithm>
#include <utility>
#include <vector>

namespace dwe::game::card_duel {

namespace {

// The computer draws its own numbers, apart from the duel's, so its mistakes never change a
// shuffle.
constexpr std::uint64_t ComputerSeedSalt = 0x9e3779b97f4a7c15ULL;

} // namespace

DuelSide sideOf(const DeckDef& deck) {
  return {.deck = deck.cards, .style = deck.style, .partners = {}, .deckId = deck.id};
}

core::Result<Match> Match::start(const CardDuelData& data, const MatchSetup& setup) {
  DuelEvents events;
  auto duel = Duel::start(data, setup.duel, &events);
  if (!duel) {
    return std::unexpected(duel.error());
  }
  const std::uint8_t human = setup.human & 1U;
  Match match{std::move(*duel), DuelAi{data.ai(), setup.duel.seed ^ ComputerSeedSalt, setup.skill},
              human};
  match.opening_.push_back(
      {.move = Move{}, .events = std::move(events), .after = match.duel_.state()});
  if (auto played = match.playComputer(match.opening_); !played) {
    return std::unexpected(played.error());
  }
  return match;
}

std::vector<Move> Match::moves() const {
  if (result() != MatchResult::Playing || duel_.pending().player != human_) {
    return {};
  }
  // In the attack phase the duel lists both players' attacks; only the player's are theirs.
  std::vector<Move> legal = duel_.legalMoves();
  std::erase_if(legal, [this](const Move& move) { return move.player != human_; });
  return legal;
}

core::Result<std::vector<MatchBeat>> Match::play(const Move& move) {
  const std::vector<Move> legal = moves();
  if (std::ranges::find(legal, move) == legal.end()) {
    return core::fail(core::formatMessage("card duel: move {} of player {} is not legal now",
                                          static_cast<int>(move.kind), move.player));
  }
  std::vector<MatchBeat> beats;
  if (auto played = apply(move, beats).and_then([&] { return playComputer(beats); }); !played) {
    return std::unexpected(played.error());
  }
  return beats;
}

core::Result<void> Match::playComputer(std::vector<MatchBeat>& beats) {
  while (!duel_.over() && duel_.pending().player != human_) {
    if (auto applied = apply(ai_.decide(duel_), beats); !applied) {
      return applied;
    }
  }
  return {};
}

core::Result<void> Match::apply(const Move& move, std::vector<MatchBeat>& beats) {
  auto events = duel_.apply(move);
  if (!events) {
    return std::unexpected(events.error());
  }
  beats.push_back({.move = move, .events = std::move(*events), .after = duel_.state()});
  return {};
}

void Match::concede() {
  conceded_ = true;
}

MatchResult Match::result() const {
  if (conceded_) {
    return MatchResult::Lost;
  }
  if (!duel_.over()) {
    return MatchResult::Playing;
  }
  return duel_.state().winner == static_cast<std::int8_t>(human_) ? MatchResult::Won
                                                                  : MatchResult::Lost;
}

} // namespace dwe::game::card_duel
