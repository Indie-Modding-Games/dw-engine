#include <doctest/doctest.h>

#include <string>

#include "support/DuelFixture.hpp"

namespace {

using namespace dwe::game::card_duel;
using namespace dwe::game::card_duel::test;

enum : CardId { Mill = FirstOption, Draw, Weaken, Phoenix, Bounce, Turnback };
constexpr CardId Crasher = 70;
constexpr CardId Tripler = 71;

std::vector<CardDef> optionCards() {
  return {
      option(Mill, script({action(ActionKind::MillFoeDeck, k(2))})),
      option(Draw, script({action(ActionKind::DrawOwn, k(1))}, {}, 3)),
      option(Weaken,
             script({action(ActionKind::SetFoeCircle, k(0))},
                    {condition(from(EffectSource::FoeHp), EffectCompare::Greater, k(400))})),
      option(Phoenix, script({action(ActionKind::Revive, k(100))}, {}, 1)),
      option(Bounce, script({action(ActionKind::ReturnFoeHand, k(1)),
                             action(ActionKind::ShuffleFoeDeck, k(0))})),
      option(Turnback, script({action(ActionKind::Counter, k(0))})),
      creature(Crasher, 0, Level::First, 600, {200, 100, 50}, 0, 10,
               static_cast<std::uint8_t>(CrossEffect::Crash)),
      creature(Tripler, 1, Level::Second, 900, {400, 300, 200}, 10, 20,
               static_cast<std::uint8_t>(CrossEffect::TripleVsSpecialty0)),
  };
}

DuelSide side(std::uint8_t variant) {
  DuelSide result;
  const std::array<CardId, 16> pool{Rookie,      Crasher, Rookie,    Second, Second, Third,
                                    OtherRookie, Pricey,  ArmorCard, Mill,   Draw,   Weaken,
                                    Phoenix,     Bounce,  Turnback,  Tripler};
  for (std::size_t i = 0; i < DeckSize; ++i) {
    result.deck[i] =
        i % 5 == 4 ? static_cast<CardId>(FirstEvolveCard + ((i + variant) % EvolveEffectCount))
                   : pool[(i + variant) % pool.size()];
  }
  result.partners = {Second};
  return result;
}

DuelSetup setupFor(std::uint64_t seed) {
  DuelSetup setup;
  setup.seed = seed;
  setup.sides = {side(0), side(3)};
  return setup;
}

std::string fingerprint(const DuelState& state) {
  std::string text = std::to_string(static_cast<int>(state.phase)) + "/" +
                     std::to_string(state.turnPlayer) + "/" + std::to_string(state.winner) + "/" +
                     std::to_string(state.supportRegister) + "/" + std::to_string(state.turn) +
                     "/" + std::to_string(state.random.state());
  for (const PlayerState& player : state.players) {
    for (const CardRow* row : {&player.zones.deck, &player.zones.discard, &player.zones.hand,
                               &player.zones.points, &player.zones.stack}) {
      text += "|";
      for (const CardRef card : row->slots()) {
        text += std::to_string(card) + ",";
      }
    }
    const Fighter& f = player.fighter;
    text += "|" + std::to_string(player.zones.played) + ";" + std::to_string(f.hp) + ";" +
            std::to_string(f.statPenalty) + ";" + std::to_string(f.specialty) + ";" +
            std::to_string(player.wins) + ";" + std::to_string(f.baseAttacks[0]) + ";" +
            std::to_string(f.attackChoice);
  }
  return text;
}

void checkInvariants(const DuelState& state) {
  for (const PlayerState& player : state.players) {
    REQUIRE(cardsOf(player) == DeckSize);
    REQUIRE(player.fighter.hp >= 0);
    REQUIRE(player.fighter.hp <= state.rules.statCap);
    REQUIRE(player.wins <= state.rules.winsNeeded);
  }
}

// Plays random legal moves (from a stream apart from the duel's) and returns the duel.
Duel playout(const CardDuelData& data, std::uint64_t seed, std::vector<DuelEvents>* log,
             std::size_t limit = 600) {
  auto duel = Duel::start(data, setupFor(seed));
  REQUIRE(duel.has_value());
  dwe::ruleset::Random chooser{seed * 31U + 7U};
  for (std::size_t i = 0; i < limit && !duel->over(); ++i) {
    const std::vector<Move> moves = duel->legalMoves();
    REQUIRE_FALSE(moves.empty());
    auto events = duel->apply(
        moves[static_cast<std::size_t>(chooser.below(static_cast<std::int32_t>(moves.size())))]);
    REQUIRE(events.has_value());
    checkInvariants(duel->state());
    if (log != nullptr) {
      log->push_back(*events);
    }
  }
  return *std::move(duel);
}

TEST_CASE("duel start: both decks shuffled, the first player draws four and decides on a redraw") {
  const CardDuelData data = makeData(optionCards());
  DuelSetup setup = setupFor(5);
  setup.firstPlayer = 1;
  auto duel = Duel::start(data, setup);
  REQUIRE(duel.has_value());
  CHECK(duel->pending().player == 1);
  CHECK(duel->state().player(1).zones.hand.count() == 4);
  CHECK(duel->state().player(0).zones.hand.count() == 0);
  CHECK(duel->state().player(0).zones.points.size() == 8);
  checkInvariants(duel->state());
}

TEST_CASE("duel start: the first player is rolled from the seed, the same for the same seed") {
  const CardDuelData data = makeData(optionCards());
  auto first = Duel::start(data, setupFor(11));
  auto second = Duel::start(data, setupFor(11));
  REQUIRE(first.has_value());
  REQUIRE(second.has_value());
  CHECK(fingerprint(first->state()) == fingerprint(second->state()));
}

TEST_CASE("duel start fails on a card the data lacks") {
  const CardDuelData data = makeData();
  DuelSetup setup = setupFor(1);
  setup.sides[0].deck[3] = 999;
  CHECK_FALSE(Duel::start(data, setup).has_value());
}

TEST_CASE("a move that is not legal now is refused and changes nothing") {
  const CardDuelData data = makeData(optionCards());
  auto duel = Duel::start(data, setupFor(2));
  REQUIRE(duel.has_value());
  const std::string before = fingerprint(duel->state());
  const std::uint8_t other = duel->pending().player ^ 1U;
  CHECK_FALSE(
      duel->apply({.kind = MoveKind::KeepHand, .player = other, .index = NoCard}).has_value());
  CHECK_FALSE(duel->apply({.kind = MoveKind::Attack, .player = 0, .index = 0}).has_value());
  CHECK(fingerprint(duel->state()) == before);
  CHECK(duel->moves().empty());
}

TEST_CASE("random duels keep every card and HP in bounds and end") {
  const CardDuelData data = makeData(optionCards());
  std::size_t finished = 0;
  std::array<std::size_t, static_cast<std::size_t>(EventKind::DuelOver) + 1> seen{};
  for (std::uint64_t seed = 1; seed <= 40; ++seed) {
    std::vector<DuelEvents> log;
    const Duel duel = playout(data, seed, &log, 2000);
    finished += duel.over() ? 1U : 0U;
    for (const DuelEvents& events : log) {
      for (const DuelEvent& event : events) {
        ++seen[static_cast<std::size_t>(event.kind)];
      }
    }
  }
  CHECK(finished == 40);
  for (const EventKind kind :
       {EventKind::Knockout, EventKind::Revived, EventKind::Evolved, EventKind::ActionApplied,
        EventKind::CrossEffect, EventKind::PointsCharged}) {
    INFO("event kind ", static_cast<int>(kind));
    CHECK(seen[static_cast<std::size_t>(kind)] > 0);
  }
}

TEST_CASE("a duel replays from seed, decks and moves: the same state and the same events") {
  const CardDuelData data = makeData(optionCards());
  for (std::uint64_t seed = 100; seed < 110; ++seed) {
    std::vector<DuelEvents> log;
    const Duel played = playout(data, seed, &log);
    auto replayed = Duel::replay(data, played.setup(), played.moves());
    REQUIRE(replayed.has_value());
    CHECK(fingerprint(replayed->state()) == fingerprint(played.state()));

    auto again = Duel::start(data, played.setup());
    REQUIRE(again.has_value());
    for (std::size_t i = 0; i < played.moves().size(); ++i) {
      auto events = again->apply(played.moves()[i]);
      REQUIRE(events.has_value());
      CHECK(*events == log[i]);
    }
  }
}

TEST_CASE("the rules are data: one win can end the duel") {
  const CardDuelData data = makeData(optionCards());
  DuelSetup setup = setupFor(7);
  setup.rules.winsNeeded = 1;
  auto duel = Duel::start(data, setup);
  REQUIRE(duel.has_value());
  dwe::ruleset::Random chooser{3};
  while (!duel->over()) {
    const std::vector<Move> moves = duel->legalMoves();
    REQUIRE(duel->apply(
        moves[static_cast<std::size_t>(chooser.below(static_cast<std::int32_t>(moves.size())))]));
  }
  const auto winner = static_cast<std::size_t>(duel->state().winner);
  CHECK(duel->state().player(winner).wins <= 1);
  CHECK(duel->state().player(winner ^ 1U).wins == 0);
}

} // namespace
