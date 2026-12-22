#include <doctest/doctest.h>
#include <rules/Turn.hpp>

#include <algorithm>

#include "support/DuelFixture.hpp"

namespace {

using namespace dwe::game::card_duel;
using namespace dwe::game::card_duel::test;

constexpr CardId Glass = 60;
constexpr CardId Reviver = 61;

struct TurnTable : Table {
  TurnTable()
      : Table({creature(Glass, 0, Level::First, 100, {100, 100, 100}), [] {
                 CardDef card = creature(Reviver, 0, Level::First, 100, {100, 100, 100});
                 card.support = script({action(ActionKind::Revive, k(200))});
                 return card;
               }()}) {}

  bool legal(const Move& move) const {
    const std::vector<Move> moves = legalMovesOf(state);
    return std::ranges::find(moves, move) != moves.end();
  }
  void play(MoveKind kind, std::uint8_t player = 0, CardRef index = NoCard) {
    const Move move{.kind = kind, .player = player, .index = index};
    REQUIRE(legal(move));
    applyMove(state, move, &events);
  }
  // Two first-level creatures; player 0 has one point card, the target at 1 and the evolve card
  // at 2, plays the card and evolves.
  void evolveWith(CardId target, EvolveEffect effect) {
    active(0, 0, Rookie);
    active(1, 0, Rookie);
    points(0, 5, Rookie);
    hand(0, 1, target);
    hand(0, 2, FirstEvolveCard + static_cast<CardId>(effect));
    state.phase = Phase::PlayEvolveCard;
    play(MoveKind::PlayEvolveCard, 0, 2);
    play(MoveKind::Evolve, 0, 1);
  }
  // Player 0's second level against player 1's 100 HP creature, both with cards in the deck,
  // and both attacks chosen.
  void fightGlass(bool withDecks) {
    active(0, 0, Second);
    active(1, 0, Glass);
    if (withDecks) {
      deck(0, {10, 11, 12, 13, 14, 15});
      deck(1, {2, 3, 4, 5, 6});
    }
    beginBattle(state, &events);
    play(MoveKind::Attack, 0, 0);
    play(MoveKind::Attack, 1, 0);
  }
};

TEST_CASE("turn start: draw to four, then the redraw choice while the deck has cards") {
  TurnTable table;
  table.deck(0, {1, 2, 3, 4, 5, 6});
  beginTurn(table.state, &table.events);
  CHECK(table.zones(0).hand.count() == 4);
  CHECK(table.state.phase == Phase::Redraw);
  table.play(MoveKind::Redraw);
  CHECK(table.zones(0).discard.count() == 4);
  CHECK(table.zones(0).hand.count() == 2);
  CHECK(table.state.phase == Phase::Place);
}

TEST_CASE("turn start: no creature anywhere forces redraws, and an empty deck loses the duel") {
  TurnTable table;
  for (CardRef ref = 1; ref <= 6; ++ref) {
    table.setCard(0, ref, FirstEvolveCard);
  }
  table.deck(0, {1, 2, 3, 4, 5, 6});
  beginTurn(table.state, &table.events);
  CHECK(table.state.phase == Phase::Over);
  CHECK(table.state.winner == 1);
  CHECK(table.events.back().value == static_cast<std::int32_t>(DuelEndReason::NoCreatures));
}

TEST_CASE("placing a higher level weakens it by its level") {
  TurnTable table;
  table.hand(0, 1, Third);
  table.state.phase = Phase::Place;
  table.play(MoveKind::Place, 0, 1);
  CHECK(table.fighter(0).statPenalty == 3);
  CHECK(table.fighter(0).hp == 370);
  CHECK(table.fighter(0).baseAttacks == std::array<std::int32_t, 3>{220, 150, 70});
}

TEST_CASE("charging points, then no evolve and no foe creature ends the turn") {
  TurnTable table;
  table.active(0, 0, Rookie);
  table.hand(0, 1, Second);
  table.deck(1, {1, 2, 3, 4, 5});
  table.state.phase = Phase::ChargePoints;
  table.play(MoveKind::ChargePoints, 0, 1);
  CHECK(table.zones(0).points.contains(1));
  CHECK(table.state.turnPlayer == 1);
  CHECK(table.state.phase == Phase::Redraw);
  CHECK(table.fighter(0).hasBattled);
}

TEST_CASE("a plain evolve spends the points and offers another evolve") {
  TurnTable table;
  table.active(0, 0, Rookie);
  table.active(1, 0, Rookie);
  table.points(0, 5, Rookie);
  table.points(0, 6, Rookie);
  table.hand(0, 1, Second);
  offerEvolve(table.state, &table.events);
  REQUIRE(table.state.phase == Phase::Evolve);
  table.play(MoveKind::Evolve, 0, 1);
  CHECK(table.state.phase == Phase::Attack);
  CHECK(table.zones(0).discard.count() == 2);
  CHECK(table.zones(0).points.emptyCount() == 8);
  CHECK(table.zones(0).stack.top() == 1);
}

TEST_CASE("an evolve card with a target: skip discards it, cancel gives it back to its hand slot") {
  TurnTable table;
  table.active(0, 0, Rookie);
  table.active(1, 0, Rookie);
  table.hand(0, 1, Second);
  table.hand(0, 2, FirstEvolveCard + static_cast<CardId>(EvolveEffect::Free));
  offerEvolveCard(table.state, &table.events);
  table.play(MoveKind::PlayEvolveCard, 0, 2);
  REQUIRE(table.state.phase == Phase::EvolveTarget);
  table.play(MoveKind::CancelEvolveCard);
  CHECK(table.zones(0).hand.at(1) == 2);
  CHECK(table.state.phase == Phase::PlayEvolveCard);
  table.play(MoveKind::PlayEvolveCard, 0, 2);
  table.play(MoveKind::Skip);
  CHECK(table.zones(0).discard.contains(2));
  CHECK(table.state.phase == Phase::Attack);
}

TEST_CASE("an evolve card that keeps the points resets the weakening") {
  TurnTable table;
  table.evolveWith(Second, EvolveEffect::Free);
  CHECK(table.zones(0).points.count() == 1);
  CHECK(table.fighter(0).hp == 1000);
  CHECK(table.zones(0).stack.count() == 2);
}

TEST_CASE("the same-level evolve card replaces the active creature and spends the points") {
  TurnTable table;
  table.evolveWith(OtherRookie, EvolveEffect::SameLevel);
  CHECK(table.zones(0).stack.count() == 1);
  CHECK(table.state.player(0).active() == 1);
  CHECK(table.zones(0).points.count() == 0);
  CHECK(table.zones(0).discard.contains(0));
}

TEST_CASE("devolve: the creature below comes back unweakened with double HP, then battle") {
  TurnTable table;
  table.active(0, 0, Rookie);
  table.active(0, 1, Second);
  table.active(1, 0, Rookie);
  table.hand(0, 2, FirstEvolveCard + static_cast<CardId>(EvolveEffect::Devolve));
  table.fighter(0).statPenalty = 2;
  table.state.phase = Phase::PlayEvolveCard;
  table.play(MoveKind::PlayEvolveCard, 0, 2);
  CHECK(table.state.player(0).active() == 0);
  CHECK(table.fighter(0).hp == 1000);
  CHECK(table.fighter(0).statPenalty == 0);
  CHECK(table.zones(0).discard.contains(1));
  CHECK(table.zones(0).discard.contains(2));
  CHECK(table.state.phase == Phase::Attack);
}

TEST_CASE("an evolve card with no effect is discarded and the plain evolve comes next") {
  TurnTable table;
  table.active(0, 0, Rookie);
  table.active(1, 0, Rookie);
  table.hand(0, 2, FirstEvolveCard + static_cast<CardId>(EvolveEffect::SkipLevel));
  table.state.phase = Phase::PlayEvolveCard;
  table.play(MoveKind::PlayEvolveCard, 0, 2);
  CHECK(table.zones(0).discard.contains(2));
  CHECK(table.state.phase == Phase::Attack);
}

TEST_CASE("battle phase: both attacks, the defender's support, the attacker's, then the strikes") {
  TurnTable table;
  table.active(0, 0, Second);
  table.active(1, 0, Rookie);
  table.hand(1, 1, Rookie);
  table.deck(0, {2, 3, 4, 5, 6});
  table.deck(1, {2, 3, 4, 5, 6});
  beginBattle(table.state, &table.events);
  CHECK(table.legal({.kind = MoveKind::Attack, .player = 1, .index = 2}));
  table.play(MoveKind::Attack, 1, 2);
  table.play(MoveKind::Attack, 0, 1);
  REQUIRE(table.state.phase == Phase::DefenderSupport);
  table.play(MoveKind::Support, 1, 1);
  REQUIRE(table.state.phase == Phase::AttackerSupport);
  table.play(MoveKind::SupportFromDeck, 0);
  CHECK(table.fighter(1).hp == 100);
  CHECK(table.fighter(0).hp == 900);
  CHECK(table.zones(1).discard.contains(1));
  CHECK(table.zones(0).discard.contains(6));
  CHECK(table.state.turnPlayer == 1);
}

TEST_CASE("knockout: the foe wins a point and the knocked-out stack goes to the discard pile") {
  TurnTable table;
  table.fightGlass(true);
  table.play(MoveKind::Skip, 1);
  table.play(MoveKind::Skip, 0);
  CHECK(table.state.player(0).wins == 1);
  CHECK(table.zones(1).stack.count() == 0);
  CHECK(table.zones(1).discard.contains(0));
  CHECK(table.state.turnPlayer == 1);
}

TEST_CASE(
    "knockout with revive: the foe still wins a point, the creature stays with the revive HP") {
  TurnTable table;
  table.hand(1, 7, Reviver);
  table.fightGlass(true);
  table.play(MoveKind::Support, 1, 7);
  table.play(MoveKind::Skip, 0);
  CHECK(table.state.player(0).wins == 1);
  CHECK(table.fighter(1).hp == 200);
  CHECK(table.state.player(1).active() == 0);
}

TEST_CASE("the duel ends at the wins needed, and revive cannot stop the last one") {
  TurnTable table;
  table.state.rules.winsNeeded = 1;
  table.hand(1, 7, Reviver);
  table.fightGlass(false);
  table.play(MoveKind::Support, 1, 7);
  CHECK(table.state.phase == Phase::Over);
  CHECK(table.state.winner == 0);
  CHECK(table.zones(1).stack.count() == 0);
}

TEST_CASE("the duel ends when the knocked-out player has no creature left anywhere") {
  TurnTable table;
  table.fightGlass(false);
  CHECK(table.state.phase == Phase::Over);
  CHECK(table.events.back().value == static_cast<std::int32_t>(DuelEndReason::NoCreatures));
}

} // namespace
