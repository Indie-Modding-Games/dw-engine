#include <dwe/game/coop/protocol.hpp>
#include <dwe/game/coop/training_session.hpp>

#include <doctest/doctest.h>

#include <algorithm>
#include <array>
#include <cstdint>
#include <optional>
#include <random>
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

namespace {

// A link that loses, repeats, delays and reorders what it carries.
struct FaultyPipe {
  struct Letter {
    double at = 0.0;
    Message message;
  };
  std::vector<Letter> letters;
  bool up = true;

  void send(const Message& message, double now, std::mt19937& random) {
    if (!up) {
      return;
    }
    std::uniform_real_distribution<double> chance{0.0, 1.0};
    if (chance(random) < 0.15) {
      return;
    }
    const int copies = chance(random) < 0.1 ? 2 : 1;
    for (int copy = 0; copy < copies; ++copy) {
      letters.push_back({.at = now + (chance(random) * 0.4), .message = message});
    }
  }
  std::vector<Message> due(double now) {
    std::vector<Message> out;
    std::erase_if(letters, [&](const Letter& letter) {
      if (letter.at > now) {
        return false;
      }
      out.push_back(letter.message);
      return true;
    });
    return out;
  }
};

constexpr std::int64_t FramesPerMinute = 20;
constexpr std::int64_t FramesPerHour = FramesPerMinute * 60;
constexpr double TickSeconds = 0.05;

// One player's game: its course, its partner's own time and its link.
struct SoakPlayer {
  enum class Course : std::uint8_t { None, Waiting, Running, Awarding, Releasing };

  explicit SoakPlayer(PlayerId id) : client{id} {}

  TrainingClient client;
  Course course = Course::None;
  std::int64_t endsAt = 0;
  std::int64_t partnerStart = 0;
  bool stuck = false;
  bool asleep = false;
  std::int64_t wakeAt = 0;
  bool linked = true;
  std::int64_t rejoinAt = 0;
  // The partner: the world frame it lived to, the frames it lived and the days it counted.
  std::int64_t livedUntil = 0;
  std::int64_t lived = 0;
  std::int64_t joinedAt = 0;
  FaultyPipe up;
  FaultyPipe down;
  std::uint32_t grantedSession = 0;
  std::int64_t grantedAt = 0;

  [[nodiscard]] std::int64_t leadFrames(std::int64_t world) const {
    return std::max<std::int64_t>(livedUntil - world, 0);
  }
  // The lead as the player's game tells it: whole minutes, rounded up.
  [[nodiscard]] std::int32_t leadMinutes(std::int64_t world) const {
    return static_cast<std::int32_t>((leadFrames(world) + FramesPerMinute - 1) / FramesPerMinute);
  }
  // A course let go without its award: the partner lives the world's time it stood for.
  void catchUp(std::int64_t world) {
    if (world > livedUntil) {
      lived += world - livedUntil;
      livedUntil = world;
    }
  }
};

struct SoakTally {
  int sessions = 0;
  int refusals = 0;
  int watchdogs = 0;
  int jumps = 0;
  int disconnects = 0;
};

// The partner lives the world's frames from `from` to `to` it has not lived yet, unless a course
// holds it.
void live(SoakPlayer& player, std::int64_t from, std::int64_t to, bool held) {
  if (held) {
    return;
  }
  const std::int64_t start = std::max(from, player.livedUntil);
  if (to > start) {
    player.lived += to - start;
  }
  player.livedUntil = std::max(player.livedUntil, to);
}

SoakTally soak(std::uint32_t seed, std::size_t players, int steps) {
  std::mt19937 random{seed};
  std::uniform_real_distribution<double> chance{0.0, 1.0};
  TrainingBounds bounds;
  bounds.running = 90.0;
  bounds.spots = 2;
  TrainingHost host{bounds};
  std::vector<SoakPlayer> games;
  for (PlayerId id = 0; id < players; ++id) {
    games.emplace_back(id);
    if (id != HostPlayerId) {
      host.join(id);
    }
  }
  const std::array<std::string, 2> courses{"trn_hp", "trn_mp"};
  std::int64_t world = 0;
  SoakTally tally;
  const auto toHost = [&](SoakPlayer& game, const Message& message, double now) {
    const PlayerId from = static_cast<PlayerId>(&game - games.data());
    if (const auto* ask = std::get_if<TrainingAsk>(&message)) {
      if (const auto answer = host.ask(from, *ask, now)) {
        if (from == HostPlayerId) {
          game.client.hear(*answer, now);
        } else {
          game.down.send(*answer, now, random);
        }
      }
    } else if (const auto* report = std::get_if<TrainingReport>(&message)) {
      host.report(from, *report, now);
    }
  };
  for (int step = 0; step < steps; ++step) {
    const double now = step * TickSeconds;
    const std::int64_t before = world;
    world += 1;
    for (SoakPlayer& game : games) {
      live(game, before, world, game.course == SoakPlayer::Course::Running);
    }
    for (std::size_t index = 0; index < games.size(); ++index) {
      SoakPlayer& game = games.at(index);
      const auto id = static_cast<PlayerId>(index);
      if (!game.linked) {
        if (world >= game.rejoinAt) {
          game.linked = true;
          game.up.up = true;
          game.down.up = true;
          game.joinedAt = world;
          game.livedUntil = world;
          game.lived = 0;
          host.join(id);
        }
        continue;
      }
      for (const Message& message : game.down.due(now)) {
        if (const auto* answer = std::get_if<TrainingAnswer>(&message)) {
          game.client.hear(*answer, now);
        } else if (const auto* table = std::get_if<TrainingTable>(&message)) {
          game.client.hear(*table);
        }
      }
      game.client.tick(now);
      if (game.client.takeAbort()) {
        ++tally.watchdogs;
        if (game.course == SoakPlayer::Course::Running) {
          game.catchUp(world);
        }
        game.course = SoakPlayer::Course::None;
        game.stuck = false;
        game.client.phase(TrainingPhase::Idle, now);
      }
      switch (game.client.gate()) {
      case TrainingClient::Gate::Go:
        game.client.taken();
        game.course = SoakPlayer::Course::Running;
        game.partnerStart = std::max(game.livedUntil, world);
        game.grantedSession = game.client.session();
        game.grantedAt = world;
        game.endsAt = world + (chance(random) < 0.5 ? 41 : 1241);
        game.stuck = chance(random) < 0.03;
        game.client.phase(TrainingPhase::Running, now);
        break;
      case TrainingClient::Gate::Refused:
        ++tally.refusals;
        game.client.taken();
        game.course = SoakPlayer::Course::None;
        break;
      default:
        break;
      }
      if (game.asleep && world >= game.wakeAt) {
        game.asleep = false;
      }
      const double roll = chance(random);
      if (id != HostPlayerId && roll < 0.0005) {
        // The link drops: the host lets its session go, its game goes back to the title.
        ++tally.disconnects;
        (void)host.leave(id);
        game.linked = false;
        game.up = {};
        game.down = {};
        game.up.up = false;
        game.down.up = false;
        game.rejoinAt = world + 200 + static_cast<std::int64_t>(chance(random) * 2000);
        game.course = SoakPlayer::Course::None;
        game.stuck = false;
        game.asleep = false;
        game.client = TrainingClient{id};
        continue;
      }
      if (game.course == SoakPlayer::Course::None && !game.asleep &&
          game.client.gate() == TrainingClient::Gate::None) {
        if (roll < 0.02) {
          game.course = SoakPlayer::Course::Waiting;
          game.client.want(courses.at(chance(random) < 0.5 ? 0 : 1), game.leadMinutes(world), now);
        } else if (roll < 0.021) {
          game.asleep = true;
          game.wakeAt = world + 400 + static_cast<std::int64_t>(chance(random) * 3000);
        }
      } else if (game.course == SoakPlayer::Course::Running && !game.stuck) {
        if (roll < 0.002) {
          // A map change or a battle takes the player: the course ends without its award.
          game.catchUp(world);
          game.course = SoakPlayer::Course::None;
          game.client.phase(TrainingPhase::Idle, now);
        } else if (world >= game.endsAt) {
          // The award: one hour of the partner's own, after the course's start.
          game.livedUntil = std::max(game.partnerStart + FramesPerHour, game.livedUntil);
          game.lived += FramesPerHour;
          if (world > game.livedUntil) {
            game.lived += world - game.livedUntil;
            game.livedUntil = world;
          }
          CHECK(game.leadFrames(world) <= TrainingLeadCapMinutes * FramesPerMinute);
          ++tally.sessions;
          game.course = SoakPlayer::Course::Awarding;
          game.endsAt = world + 60;
          game.client.phase(TrainingPhase::Awarding, now);
        }
      } else if (game.course == SoakPlayer::Course::Awarding && world >= game.endsAt) {
        game.course = SoakPlayer::Course::Releasing;
        game.endsAt = world + 40;
        game.client.phase(TrainingPhase::Releasing, now);
      } else if (game.course == SoakPlayer::Course::Releasing && world >= game.endsAt) {
        game.course = SoakPlayer::Course::None;
        game.client.phase(TrainingPhase::Idle, now);
      }
      game.client.setLead(game.leadMinutes(world));
      game.client.setAsleep(game.asleep);
      for (const Message& message : game.client.outbox(now)) {
        if (id == HostPlayerId) {
          toHost(game, message, now);
        } else {
          game.up.send(message, now, random);
        }
      }
    }
    for (std::size_t index = 1; index < games.size(); ++index) {
      SoakPlayer& game = games.at(index);
      for (const Message& message : game.up.due(now)) {
        toHost(game, message, now);
      }
    }
    for (const TrainingRelease& released : host.tick(now)) {
      CHECK(released.end == TrainingEnd::Watchdog);
    }
    if (const std::int32_t jump = host.takeWorldJumpMinutes(); jump > 0) {
      ++tally.jumps;
      const std::int64_t from = world;
      world += jump * FramesPerMinute;
      for (SoakPlayer& game : games) {
        live(game, from, world, game.course == SoakPlayer::Course::Running);
      }
      host.worldJumped(jump);
    }
    if (host.takeChanged()) {
      games.front().client.hear(host.table());
      for (std::size_t index = 1; index < games.size(); ++index) {
        games.at(index).down.send(host.table(), now, random);
      }
    } else if (step % 20 == 0) {
      for (std::size_t index = 1; index < games.size(); ++index) {
        games.at(index).down.send(host.table(), now, random);
      }
    }
    const std::string broken = host.broken(now);
    CHECK_MESSAGE(broken.empty(), broken);
    if (!broken.empty()) {
      return tally;
    }
    for (std::size_t index = 0; index < games.size(); ++index) {
      const SoakPlayer& game = games.at(index);
      if (game.linked && game.course != SoakPlayer::Course::Running) {
        // Nothing lived twice, nothing lost: the partner's frames are the world's since it joined
        // plus its lead.
        REQUIRE(game.lived == (world - game.joinedAt) + game.leadFrames(world));
      }
    }
  }
  return tally;
}

} // namespace

TEST_CASE("robust training: soak, 2 to 4 players on faulty links, invariants every tick") {
  // Seeds are fixed so a failure is reproducible; the failing seed is printed.
  constexpr int Steps = 20'000;
  SoakTally total;
  for (std::size_t players = 2; players <= MaxPlayers; ++players) {
    for (std::uint32_t seed = 1; seed <= 6; ++seed) {
      CAPTURE(players);
      CAPTURE(seed);
      const SoakTally tally = soak(seed * 7919U, players, Steps);
      total.sessions += tally.sessions;
      total.refusals += tally.refusals;
      total.watchdogs += tally.watchdogs;
      total.jumps += tally.jumps;
      total.disconnects += tally.disconnects;
    }
  }
  MESSAGE("soak: ", total.sessions, " sessions, ", total.refusals, " refusals, ", total.watchdogs,
          " watchdog releases, ", total.jumps, " world jumps, ", total.disconnects, " disconnects");
  CHECK(total.sessions > 100);
  CHECK(total.refusals > 0);
  CHECK(total.watchdogs > 0);
  CHECK(total.jumps > 0);
  CHECK(total.disconnects > 0);
}
