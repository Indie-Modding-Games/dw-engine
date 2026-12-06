#include <CoopProtocol.hpp>
#include <CoopTrainingSession.hpp>

#include <doctest/doctest.h>

#include <cstdint>
#include <optional>
#include <string>
#include <variant>
#include <vector>

// apps/docs/architecture/coop-training.md, "Robust sessions" (#460).
using namespace dwe::game::coop;

namespace {

TrainingAsk askOf(PlayerId player, std::uint32_t session, std::string course,
                  std::int32_t lead = 0) {
  return {.player = player, .session = session, .course = std::move(course), .leadMinutes = lead};
}

TrainingReport reportOf(PlayerId player, std::uint32_t session, TrainingPhase phase,
                        std::int32_t lead = 0, bool asleep = false) {
  return {
      .player = player, .session = session, .phase = phase, .leadMinutes = lead, .asleep = asleep};
}

TrainingHost hostWith(std::initializer_list<PlayerId> guests, TrainingBounds bounds = {}) {
  TrainingHost host{bounds};
  for (const PlayerId guest : guests) {
    host.join(guest);
  }
  return host;
}

} // namespace

TEST_CASE("robust training: the host grants a machine's spots in order and refuses past them") {
  TrainingBounds bounds;
  bounds.spots = 2;
  TrainingHost host = hostWith({1, 2, 3}, bounds);
  const auto first = host.ask(0, askOf(0, 1, "trn_hp"), 0.0);
  const auto second = host.ask(1, askOf(1, 1, "trn_hp"), 0.0);
  const auto third = host.ask(2, askOf(2, 1, "trn_hp"), 0.0);
  const auto elsewhere = host.ask(3, askOf(3, 1, "trn_mp"), 0.0);
  REQUIRE(first);
  REQUIRE(second);
  REQUIRE(third);
  REQUIRE(elsewhere);
  CHECK(first->refusal == TrainingRefusal::None);
  CHECK(first->spot == 0);
  CHECK(second->spot == 1);
  CHECK(third->refusal == TrainingRefusal::NoSpot);
  CHECK(elsewhere->spot == 0);
  CHECK(host.seat(1).phase == TrainingPhase::Granted);
  CHECK(host.seat(2).phase == TrainingPhase::Idle);
  CHECK(host.broken(0.0).empty());
  // A spot let go is the next one's.
  host.report(0, reportOf(0, 1, TrainingPhase::Idle), 1.0);
  const auto again = host.ask(2, askOf(2, 2, "trn_hp"), 1.0);
  REQUIRE(again);
  CHECK(again->refusal == TrainingRefusal::None);
  CHECK(again->spot == 0);
}

TEST_CASE("robust training: a partner too far ahead of the world is refused with the minutes "
          "left") {
  TrainingHost host = hostWith({1});
  const auto answer = host.ask(1, askOf(1, 1, "trn_hp", 121), 0.0);
  REQUIRE(answer);
  CHECK(answer->refusal == TrainingRefusal::Exhausted);
  CHECK(answer->waitMinutes == 1);
  CHECK(host.seat(1).phase == TrainingPhase::Idle);
  CHECK(leadWaitMinutes(120) == 0);
  CHECK(leadWaitMinutes(179) == 59);

  // The player's own game refuses before it asks.
  TrainingClient client{1};
  client.want("trn_hp", 150, 0.0);
  CHECK(client.gate() == TrainingClient::Gate::Refused);
  CHECK(client.refusal() == TrainingRefusal::Exhausted);
  CHECK(client.waitMinutes() == 30);
  CHECK(client.session() == 0);
  for (const Message& message : client.outbox(0.0)) {
    CHECK_FALSE(std::holds_alternative<TrainingAsk>(message));
  }
}

TEST_CASE("robust training: a session goes through every phase once; repeated, late and "
          "out-of-order words change nothing") {
  TrainingHost host = hostWith({1});
  REQUIRE(host.ask(1, askOf(1, 1, "trn_hp"), 0.0));
  // The same ask again gets the same answer and changes nothing.
  const auto repeated = host.ask(1, askOf(1, 1, "trn_hp"), 0.1);
  REQUIRE(repeated);
  CHECK(repeated->spot == 0);
  host.report(1, reportOf(1, 1, TrainingPhase::Running), 0.2);
  CHECK(host.seat(1).phase == TrainingPhase::Running);
  // The award came before a lost word of the course: forward only.
  host.report(1, reportOf(1, 1, TrainingPhase::Awarding, 59), 30.0);
  host.report(1, reportOf(1, 1, TrainingPhase::Running, 59), 30.1);
  CHECK(host.seat(1).phase == TrainingPhase::Awarding);
  CHECK(host.seat(1).leadMinutes == 59);
  host.report(1, reportOf(1, 1, TrainingPhase::Releasing, 59), 31.0);
  host.report(1, reportOf(1, 1, TrainingPhase::Idle, 59), 32.0);
  CHECK(host.seat(1).phase == TrainingPhase::Idle);
  CHECK(host.seat(1).ended == TrainingEnd::Released);
  // A late word of the ended session and an older ask do nothing.
  host.report(1, reportOf(1, 1, TrainingPhase::Running, 59), 33.0);
  CHECK(host.seat(1).phase == TrainingPhase::Idle);
  CHECK_FALSE(host.ask(1, askOf(1, 0, "trn_hp"), 33.0));
  CHECK(host.broken(33.0).empty());
  // A report for a player the link did not name is the link's player's: player 2 is not here.
  host.report(2, reportOf(2, 1, TrainingPhase::Running), 33.0);
  CHECK(host.seat(2).phase == TrainingPhase::Idle);
}

TEST_CASE("robust training: every phase has a watchdog; its player's game hears the release") {
  const TrainingBounds bounds;
  for (const TrainingPhase phase : {TrainingPhase::Granted, TrainingPhase::Running,
                                    TrainingPhase::Awarding, TrainingPhase::Releasing}) {
    CAPTURE(static_cast<int>(phase));
    TrainingHost host = hostWith({1});
    TrainingClient client{1};
    client.want("trn_hp", 0, 0.0);
    for (const Message& message : client.outbox(0.0)) {
      if (const auto* ask = std::get_if<TrainingAsk>(&message)) {
        const auto answer = host.ask(1, *ask, 0.0);
        REQUIRE(answer);
        client.hear(*answer, 0.0);
      }
    }
    REQUIRE(client.gate() == TrainingClient::Gate::Go);
    client.taken();
    if (phase != TrainingPhase::Granted) {
      client.phase(phase, 0.0);
      host.report(1, reportOf(1, 1, phase), 0.0);
    }
    REQUIRE(host.seat(1).phase == phase);
    const double bound = *phaseBound(bounds, phase);
    CHECK(host.tick(bound - 0.1).empty());
    const std::vector<TrainingRelease> expired = host.tick(bound + 0.1);
    REQUIRE(expired.size() == 1);
    CHECK(expired.front().end == TrainingEnd::Watchdog);
    CHECK(host.seat(1).phase == TrainingPhase::Idle);
    CHECK(host.seat(1).ended == TrainingEnd::Watchdog);
    client.hear(host.table());
    CHECK(client.takeAbort());
    CHECK_FALSE(client.takeAbort());
    client.phase(TrainingPhase::Idle, bound + 0.2);
    CHECK(client.outbox(bound + 0.2).empty());
  }
}

TEST_CASE("robust training: a player that leaves frees its spot; back, it starts afresh") {
  TrainingHost host = hostWith({1, 2});
  REQUIRE(host.ask(1, askOf(1, 7, "trn_hp"), 0.0));
  host.report(1, reportOf(1, 7, TrainingPhase::Running), 0.1);
  const auto left = host.leave(1);
  REQUIRE(left);
  CHECK(left->end == TrainingEnd::LinkLost);
  CHECK_FALSE(host.connected(1));
  CHECK(host.seat(1).phase == TrainingPhase::Idle);
  CHECK(host.broken(0.2).empty());
  const auto taken = host.ask(2, askOf(2, 1, "trn_hp"), 0.2);
  REQUIRE(taken);
  CHECK(taken->spot == 0);
  // A word from a player that left is nothing.
  CHECK_FALSE(host.ask(1, askOf(1, 8, "trn_hp"), 0.3));
  host.join(1);
  const auto back = host.ask(1, askOf(1, 1, "trn_hp"), 0.4);
  REQUIRE(back);
  CHECK(back->refusal == TrainingRefusal::None);
  CHECK(back->spot == 1);
}

TEST_CASE("robust training: a new ask while the host still holds the last session replaces it; an "
          "interruption ends it") {
  TrainingHost host = hostWith({1});
  REQUIRE(host.ask(1, askOf(1, 1, "trn_hp"), 0.0));
  host.report(1, reportOf(1, 1, TrainingPhase::Running), 0.1);
  const auto next = host.ask(1, askOf(1, 2, "trn_mp"), 5.0);
  REQUIRE(next);
  CHECK(next->refusal == TrainingRefusal::None);
  CHECK(host.seat(1).course == "trn_mp");
  CHECK(host.seat(1).session == 2);
  const auto cut = host.interrupt(1, TrainingEnd::MapChanged);
  REQUIRE(cut);
  CHECK(cut->session == 2);
  CHECK(host.seat(1).ended == TrainingEnd::MapChanged);
  CHECK_FALSE(host.interrupt(1, TrainingEnd::MapChanged));
}

TEST_CASE("robust training: an ask the host never answers gives up; a late grant is let go") {
  TrainingHost host = hostWith({1});
  TrainingClient client{1};
  client.want("trn_hp", 0, 0.0);
  std::vector<Message> sent = client.outbox(0.0);
  REQUIRE(sent.size() == 1);
  CHECK(client.outbox(0.1).empty());
  CHECK(client.outbox(0.6).size() == 1);
  client.tick(7.0);
  CHECK(client.gate() == TrainingClient::Gate::Refused);
  CHECK(client.refusal() == TrainingRefusal::Busy);
  client.taken();
  // The ask arrives late: the host grants it, the client does not take it and says it is idle.
  const auto answer = host.ask(1, std::get<TrainingAsk>(sent.front()), 7.5);
  REQUIRE(answer);
  client.hear(*answer, 7.5);
  CHECK(client.gate() == TrainingClient::Gate::None);
  client.hear(host.table());
  bool idleSent = false;
  for (const Message& message : client.outbox(8.0)) {
    if (const auto* report = std::get_if<TrainingReport>(&message)) {
      host.report(1, *report, 8.0);
      idleSent = report->phase == TrainingPhase::Idle;
    }
  }
  CHECK(idleSent);
  CHECK(host.seat(1).phase == TrainingPhase::Idle);
  CHECK(host.seat(1).ended == TrainingEnd::Released);
}

TEST_CASE("robust training: the world jumps when every player is busy as a session ends, by the "
          "smallest lead") {
  SUBCASE("alone in the room: one session moves the world as alone") {
    TrainingHost host;
    REQUIRE(host.ask(0, askOf(0, 1, "trn_hp"), 0.0));
    host.report(0, reportOf(0, 1, TrainingPhase::Running), 0.0);
    host.report(0, reportOf(0, 1, TrainingPhase::Awarding, 59), 2.0);
    CHECK(host.takeWorldJumpMinutes() == 59);
    CHECK(host.takeWorldJumpMinutes() == 0);
    host.worldJumped(59);
    CHECK(host.seat(0).leadMinutes == 0);
  }
  SUBCASE("a player that plays on holds the world") {
    TrainingHost host = hostWith({1});
    REQUIRE(host.ask(1, askOf(1, 1, "trn_hp"), 0.0));
    host.report(1, reportOf(1, 1, TrainingPhase::Awarding, 59), 2.0);
    CHECK(host.takeWorldJumpMinutes() == 0);
  }
  SUBCASE("one on a course with no lead yet: the world does not jump") {
    TrainingHost host = hostWith({1});
    REQUIRE(host.ask(0, askOf(0, 1, "trn_hp"), 0.0));
    host.report(0, reportOf(0, 1, TrainingPhase::Running), 0.0);
    REQUIRE(host.ask(1, askOf(1, 1, "trn_hp"), 0.0));
    host.report(1, reportOf(1, 1, TrainingPhase::Awarding, 59), 2.0);
    CHECK(host.takeWorldJumpMinutes() == 0);
  }
  SUBCASE("a sleeper and a trainer: the smaller lead") {
    TrainingHost host = hostWith({1, 2});
    host.report(2, reportOf(2, 0, TrainingPhase::Idle, 30, true), 0.0);
    REQUIRE(host.ask(0, askOf(0, 1, "trn_hp", 59), 0.0));
    host.report(0, reportOf(0, 1, TrainingPhase::Running, 59), 0.0);
    REQUIRE(host.ask(1, askOf(1, 1, "trn_hp"), 0.0));
    host.report(1, reportOf(1, 1, TrainingPhase::Awarding, 59), 2.0);
    CHECK(host.takeWorldJumpMinutes() == 30);
  }
}
