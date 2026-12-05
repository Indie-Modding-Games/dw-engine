#include <CoopProtocol.hpp>
#include <CoopTrainingSession.hpp>

#include <doctest/doctest.h>

#include <algorithm>
#include <array>
#include <cstdint>
#include <random>
#include <string_view>
#include <variant>
#include <vector>

// apps/docs/architecture/coop-training.md, "Robust sessions" (#460): 2 to 4 players' games on
// faulty links, the host's invariants checked every tick.
using namespace dwe::game::coop;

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

constexpr std::array<std::string_view, 2> Courses{"trn_hp", "trn_mp"};

// One soak: the host's table, every player's game and the world's clock.
struct SoakRun {
  SoakRun(std::uint32_t seed, std::size_t players) : random{seed}, host{boundsOf()} {
    for (PlayerId id = 0; id < players; ++id) {
      games.emplace_back(id);
      if (id != HostPlayerId) {
        host.join(id);
      }
    }
  }
  static TrainingBounds boundsOf() {
    TrainingBounds bounds;
    bounds.running = 90.0;
    bounds.spots = 2;
    return bounds;
  }
  double chance() { return std::uniform_real_distribution<double>{0.0, 1.0}(random); }

  std::mt19937 random;
  TrainingHost host;
  std::vector<SoakPlayer> games;
  std::int64_t world = 0;
  SoakTally tally;
};

void toHost(SoakRun& run, SoakPlayer& game, const Message& message, double now) {
  const auto from = static_cast<PlayerId>(&game - run.games.data());
  if (const auto* report = std::get_if<TrainingReport>(&message)) {
    run.host.report(from, *report, now);
    return;
  }
  const auto* ask = std::get_if<TrainingAsk>(&message);
  if (ask == nullptr) {
    return;
  }
  if (const auto answer = run.host.ask(from, *ask, now)) {
    if (from == HostPlayerId) {
      game.client.hear(*answer, now);
    } else {
      game.down.send(*answer, now, run.random);
    }
  }
}

void rejoinWhenDue(SoakRun& run, SoakPlayer& game, PlayerId id) {
  if (run.world < game.rejoinAt) {
    return;
  }
  game.linked = true;
  game.up.up = true;
  game.down.up = true;
  game.joinedAt = run.world;
  game.livedUntil = run.world;
  game.lived = 0;
  run.host.join(id);
}

void hearHost(SoakPlayer& game, double now) {
  for (const Message& message : game.down.due(now)) {
    if (const auto* answer = std::get_if<TrainingAnswer>(&message)) {
      game.client.hear(*answer, now);
    } else if (const auto* table = std::get_if<TrainingTable>(&message)) {
      game.client.hear(*table);
    }
  }
}

void takeAbort(SoakRun& run, SoakPlayer& game, double now) {
  if (!game.client.takeAbort()) {
    return;
  }
  ++run.tally.watchdogs;
  if (game.course == SoakPlayer::Course::Running) {
    game.catchUp(run.world);
  }
  game.course = SoakPlayer::Course::None;
  game.stuck = false;
  game.client.phase(TrainingPhase::Idle, now);
}

void takeGate(SoakRun& run, SoakPlayer& game, double now) {
  switch (game.client.gate()) {
  case TrainingClient::Gate::Go:
    game.client.taken();
    game.course = SoakPlayer::Course::Running;
    game.partnerStart = std::max(game.livedUntil, run.world);
    game.grantedSession = game.client.session();
    game.grantedAt = run.world;
    game.endsAt = run.world + (run.chance() < 0.5 ? 41 : 1241);
    game.stuck = run.chance() < 0.03;
    game.client.phase(TrainingPhase::Running, now);
    break;
  case TrainingClient::Gate::Refused:
    ++run.tally.refusals;
    game.client.taken();
    game.course = SoakPlayer::Course::None;
    break;
  default:
    break;
  }
}

// The link drops: the host lets its session go, its game goes back to the title.
void dropLink(SoakRun& run, SoakPlayer& game, PlayerId id) {
  ++run.tally.disconnects;
  (void)run.host.leave(id);
  game.linked = false;
  game.up = {};
  game.down = {};
  game.up.up = false;
  game.down.up = false;
  game.rejoinAt = run.world + 200 + static_cast<std::int64_t>(run.chance() * 2000);
  game.course = SoakPlayer::Course::None;
  game.stuck = false;
  game.asleep = false;
  game.client = TrainingClient{id};
}

void startOrSleep(SoakRun& run, SoakPlayer& game, double roll, double now) {
  if (roll < 0.02) {
    game.course = SoakPlayer::Course::Waiting;
    game.client.want(Courses.at(run.chance() < 0.5 ? 0 : 1), game.leadMinutes(run.world), now);
  } else if (roll < 0.021) {
    game.asleep = true;
    game.wakeAt = run.world + 400 + static_cast<std::int64_t>(run.chance() * 3000);
  }
}

// The award: one hour of the partner's own, after the course's start.
void award(SoakRun& run, SoakPlayer& game, double now) {
  game.livedUntil = std::max(game.partnerStart + FramesPerHour, game.livedUntil);
  game.lived += FramesPerHour;
  game.catchUp(run.world);
  CHECK(game.leadFrames(run.world) <= TrainingLeadCapMinutes * FramesPerMinute);
  ++run.tally.sessions;
  game.course = SoakPlayer::Course::Awarding;
  game.endsAt = run.world + 60;
  game.client.phase(TrainingPhase::Awarding, now);
}

void runCourse(SoakRun& run, SoakPlayer& game, double roll, double now) {
  if (roll < 0.002) {
    // A map change or a battle takes the player: the course ends without its award.
    game.catchUp(run.world);
    game.course = SoakPlayer::Course::None;
    game.client.phase(TrainingPhase::Idle, now);
  } else if (run.world >= game.endsAt) {
    award(run, game, now);
  }
}

void moveCourse(SoakRun& run, SoakPlayer& game, double roll, double now) {
  using Course = SoakPlayer::Course;
  if (game.course == Course::None && !game.asleep &&
      game.client.gate() == TrainingClient::Gate::None) {
    startOrSleep(run, game, roll, now);
  } else if (game.course == Course::Running && !game.stuck) {
    runCourse(run, game, roll, now);
  } else if (game.course == Course::Awarding && run.world >= game.endsAt) {
    game.course = Course::Releasing;
    game.endsAt = run.world + 40;
    game.client.phase(TrainingPhase::Releasing, now);
  } else if (game.course == Course::Releasing && run.world >= game.endsAt) {
    game.course = Course::None;
    game.client.phase(TrainingPhase::Idle, now);
  }
}

void sendOutbox(SoakRun& run, SoakPlayer& game, PlayerId id, double now) {
  game.client.setLead(game.leadMinutes(run.world));
  game.client.setAsleep(game.asleep);
  for (const Message& message : game.client.outbox(now)) {
    if (id == HostPlayerId) {
      toHost(run, game, message, now);
    } else {
      game.up.send(message, now, run.random);
    }
  }
}

void playerStep(SoakRun& run, PlayerId id, double now) {
  SoakPlayer& game = run.games.at(id);
  if (!game.linked) {
    rejoinWhenDue(run, game, id);
    return;
  }
  hearHost(game, now);
  game.client.tick(now);
  takeAbort(run, game, now);
  takeGate(run, game, now);
  if (game.asleep && run.world >= game.wakeAt) {
    game.asleep = false;
  }
  const double roll = run.chance();
  if (id != HostPlayerId && roll < 0.0005) {
    dropLink(run, game, id);
    return;
  }
  moveCourse(run, game, roll, now);
  sendOutbox(run, game, id, now);
}

void passTime(SoakRun& run, std::int64_t frames) {
  const std::int64_t from = run.world;
  run.world += frames;
  for (SoakPlayer& game : run.games) {
    live(game, from, run.world, game.course == SoakPlayer::Course::Running);
  }
}

void tellTable(SoakRun& run, bool everyone, double now) {
  if (everyone) {
    run.games.front().client.hear(run.host.table());
  }
  for (std::size_t index = 1; index < run.games.size(); ++index) {
    run.games.at(index).down.send(run.host.table(), now, run.random);
  }
}

void hostStep(SoakRun& run, int step, double now) {
  for (std::size_t index = 1; index < run.games.size(); ++index) {
    SoakPlayer& game = run.games.at(index);
    for (const Message& message : game.up.due(now)) {
      toHost(run, game, message, now);
    }
  }
  for (const TrainingRelease& released : run.host.tick(now)) {
    CHECK(released.end == TrainingEnd::Watchdog);
  }
  if (const std::int32_t jump = run.host.takeWorldJumpMinutes(); jump > 0) {
    ++run.tally.jumps;
    passTime(run, jump * FramesPerMinute);
    run.host.worldJumped(jump);
  }
  if (run.host.takeChanged()) {
    tellTable(run, true, now);
  } else if (step % 20 == 0) {
    tellTable(run, false, now);
  }
}

// The host's invariants, and nothing lived twice or lost: the partner's frames of a linked player
// off a course are the world's since it joined plus its lead.
bool holds(const SoakRun& run, double now) {
  const std::string broken = run.host.broken(now);
  CHECK_MESSAGE(broken.empty(), broken);
  if (!broken.empty()) {
    return false;
  }
  for (const SoakPlayer& game : run.games) {
    if (game.linked && game.course != SoakPlayer::Course::Running) {
      REQUIRE(game.lived == (run.world - game.joinedAt) + game.leadFrames(run.world));
    }
  }
  return true;
}

SoakTally soak(std::uint32_t seed, std::size_t players, int steps) {
  SoakRun run{seed, players};
  for (int step = 0; step < steps; ++step) {
    const double now = step * TickSeconds;
    passTime(run, 1);
    for (std::size_t index = 0; index < run.games.size(); ++index) {
      playerStep(run, static_cast<PlayerId>(index), now);
    }
    hostStep(run, step, now);
    if (!holds(run, now)) {
      break;
    }
  }
  return run.tally;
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
