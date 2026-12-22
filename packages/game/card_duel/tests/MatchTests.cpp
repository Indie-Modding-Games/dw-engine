#include <CardDuelMatch.hpp>

#include <doctest/doctest.h>

#include <algorithm>
#include <array>
#include <vector>

#include "support/DuelFixture.hpp"

namespace {

using namespace dwe::game::card_duel;
using namespace dwe::game::card_duel::test;

DeckDef deckOf(std::uint16_t id, std::uint8_t variant) {
  const std::array<CardId, 6> pool{Rookie, Rookie, Second, Third, OtherRookie, ArmorCard};
  DeckDef deck;
  deck.id = id;
  for (std::size_t i = 0; i < DeckSize; ++i) {
    deck.cards[i] = i % 6 == 5
                        ? static_cast<CardId>(FirstEvolveCard + ((i + variant) % EvolveEffectCount))
                        : pool[(i + variant) % pool.size()];
  }
  deck.style = {.place = 1, .attack = 1, .redraw = 1, .support = 1};
  return deck;
}

MatchSetup setupFor(std::uint64_t seed, std::uint8_t human) {
  MatchSetup setup;
  setup.duel.seed = seed;
  setup.duel.sides = {sideOf(deckOf(0, 0)), sideOf(deckOf(1, 2))};
  setup.human = human;
  setup.skill = AiSkillTiers[2];
  return setup;
}

// Plays the player's side with the first legal move each time; the beats of every play.
std::vector<std::vector<MatchBeat>> playOut(Match& match, std::size_t limit = 4000) {
  std::vector<std::vector<MatchBeat>> log;
  for (std::size_t i = 0; i < limit && match.result() == MatchResult::Playing; ++i) {
    const std::vector<Move> moves = match.moves();
    REQUIRE_FALSE(moves.empty());
    auto beats = match.play(moves.front());
    REQUIRE(beats.has_value());
    REQUIRE_FALSE(beats->empty());
    log.push_back(std::move(*beats));
  }
  return log;
}

TEST_CASE("a match waits only on the player's decisions and plays the computer's side") {
  const CardDuelData data = makeData();
  for (std::uint8_t human = 0; human < 2; ++human) {
    auto match = Match::start(data, setupFor(11, human));
    REQUIRE(match.has_value());
    CHECK_FALSE(match->opening().empty());
    CHECK(match->duel().pending().player == human);
    for (const Move& move : match->moves()) {
      CHECK(move.player == human);
    }
    const auto log = playOut(*match);
    for (const auto& beats : log) {
      CHECK(beats.front().move.player == human);
      for (std::size_t i = 1; i < beats.size(); ++i) {
        CHECK(beats[i].move.player == match->computer());
      }
    }
    REQUIRE(match->duel().over());
    CHECK(match->moves().empty());
    const bool won = match->state().winner == static_cast<std::int8_t>(human);
    CHECK(match->result() == (won ? MatchResult::Won : MatchResult::Lost));
  }
}

TEST_CASE("each beat keeps the duel as it stood after its move") {
  const CardDuelData data = makeData();
  auto match = Match::start(data, setupFor(5, 0));
  REQUIRE(match.has_value());
  const auto beats = match->play(match->moves().front());
  REQUIRE(beats.has_value());
  CHECK(beats->back().after.phase == match->state().phase);
  CHECK(beats->back().after.turn == match->state().turn);
  CHECK(beats->back().after.random.state() == match->state().random.state());
}

TEST_CASE("a match refuses a move that is not the player's to make") {
  const CardDuelData data = makeData();
  auto match = Match::start(data, setupFor(3, 1));
  REQUIRE(match.has_value());
  const Move theirs{.kind = MoveKind::Skip, .player = 0, .index = NoCard};
  CHECK_FALSE(match->play(theirs).has_value());
  CHECK(match->result() == MatchResult::Playing);
}

TEST_CASE("the same seed and moves replay the same match") {
  const CardDuelData data = makeData();
  auto first = Match::start(data, setupFor(42, 0));
  auto second = Match::start(data, setupFor(42, 0));
  REQUIRE(first.has_value());
  REQUIRE(second.has_value());
  const auto a = playOut(*first);
  const auto b = playOut(*second);
  REQUIRE(a.size() == b.size());
  for (std::size_t i = 0; i < a.size(); ++i) {
    REQUIRE(a[i].size() == b[i].size());
    for (std::size_t j = 0; j < a[i].size(); ++j) {
      CHECK(a[i][j].move == b[i][j].move);
      CHECK(a[i][j].events == b[i][j].events);
    }
  }
  CHECK(first->state().winner == second->state().winner);
}

TEST_CASE("a conceded match is lost and takes no more moves") {
  const CardDuelData data = makeData();
  auto match = Match::start(data, setupFor(9, 0));
  REQUIRE(match.has_value());
  match->concede();
  CHECK(match->result() == MatchResult::Lost);
  CHECK(match->moves().empty());
}

TEST_CASE("the strong computer beats a player who always takes the first move most of the time") {
  const CardDuelData data = makeData();
  int computerWins = 0;
  constexpr int Games = 40;
  for (int game = 0; game < Games; ++game) {
    auto match = Match::start(data, setupFor(static_cast<std::uint64_t>(game) + 100U, 0));
    REQUIRE(match.has_value());
    playOut(*match);
    computerWins += match->result() == MatchResult::Lost ? 1 : 0;
  }
  CHECK(computerWins > Games / 2);
}

} // namespace
