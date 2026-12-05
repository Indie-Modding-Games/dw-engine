#include <GameSession.hpp>
#include <SaveStorage.hpp>
#include <SessionActivities.hpp>
#include <SessionSharedClock.hpp>

#include <doctest/doctest.h>

#include <array>
#include <cstdint>
#include <cstdlib>
#include <memory>
#include <random>
#include <vector>

#include "session_fixture.hpp"

// apps/docs/architecture/coop-training.md, "Robust sessions" (#460): a partner's lead over the
// world's clock. A course takes the partner's next hour; the partner does not live that hour again
// on the world's clock, and the world's midnights still start its days once.
using dwe::game::save::MemorySaveStorage;
using dwe::session::ClockShare;
using dwe::session::GameSession;
using dwe::session::testing::newGame;
using dwe::session::testing::TestPacks;
using dwe::session::testing::Tick;

namespace {

constexpr std::int64_t FramesPerMinute = 20;
constexpr std::int64_t FramesPerHour = FramesPerMinute * 60;
constexpr std::int64_t FramesPerDay = FramesPerHour * 24;

dwe::game::partner::TrainingRequest hpCourse() {
  return {.place = "trn", .course = "hp"};
}

void run(GameSession& session, double seconds) {
  for (double passed = 0.0; passed < seconds; passed += Tick) {
    session.tick(Tick);
  }
}

// One course: held for `seconds` of the world, its award, let go.
void course(GameSession& session, double seconds) {
  session.world().lead().holdForCourse(true);
  run(session, seconds);
  REQUIRE(session.activities().train(hpCourse()).has_value());
  session.world().lead().holdForCourse(false);
}

std::int32_t hours(const GameSession& session) {
  return session.partner().state().evolution.hours;
}

std::int32_t age(const GameSession& session) {
  return session.partner().state().life.age;
}

// A player's turn: a guest hears the host's clock, then, while its lead allows, it trains one or
// two courses or none, as the dice say. How many courses it trained.
int playSomeCourses(GameSession& game, const GameSession* host, std::mt19937& random,
                    std::uniform_int_distribution<int>& pick) {
  if (host != nullptr) {
    game.world().hearWorldClock(host->world().worldTime());
  }
  if (game.world().lead().leadMinutes() + 60 > 180) {
    return 0;
  }
  const int choice = pick(random);
  const int wanted = choice == 0 ? 1 : (choice == 1 ? 2 : 0);
  int trained = 0;
  for (int batch = 0; batch < wanted && game.world().lead().leadMinutes() + 60 <= 180; ++batch) {
    game.world().lead().holdForCourse(true);
    REQUIRE(game.activities().train(hpCourse()).has_value());
    game.world().lead().holdForCourse(false);
    ++trained;
  }
  return trained;
}

// A minute of real time: the host ticks and every guest hears its clock and ticks.
void runWorldMinute(std::vector<std::unique_ptr<GameSession>>& games) {
  GameSession& host = *games.front();
  for (double passed = 0.0; passed < 60.0; passed += Tick) {
    host.tick(Tick);
    for (std::size_t index = 1; index < games.size(); ++index) {
      games.at(index)->world().hearWorldClock(host.world().worldTime());
      games.at(index)->tick(Tick);
    }
  }
}

} // namespace

TEST_CASE(
    "coop lead: a skipped course leaves its partner ahead of the world; it waits, it does not "
    "live the hour twice") {
  TestPacks packs;
  MemorySaveStorage storage;
  const auto host = newGame(packs, &storage);
  host->world().shareClock(ClockShare::Host);
  const std::int32_t before = hours(*host);
  course(*host, 2.0);
  CHECK(hours(*host) == before + 1);
  CHECK(host->world().lead().leadMinutes() >= 57);
  CHECK(host->world().lead().leadMinutes() <= 59);
  const std::int32_t food = host->partner().state().hunger.foodLevel;
  run(*host, 30.0);
  // Half an hour of the world: the partner lived none of it.
  CHECK(host->partner().state().hunger.foodLevel == food);
  CHECK(hours(*host) == before + 1);
  run(*host, 40.0);
  CHECK(host->world().lead().leadFrames() == 0);
  CHECK(host->partner().state().hunger.foodLevel < food);
  // One hour and a bit of the world, one hour of the course: the partner's hours are the world's.
  CHECK(hours(*host) == before + 1);
}

TEST_CASE(
    "coop lead: a whole course leaves no lead; the partner lives what the course ran past its "
    "hour") {
  TestPacks packs;
  MemorySaveStorage storage;
  const auto guest = newGame(packs, &storage);
  guest->world().shareClock(ClockShare::Guest);
  course(*guest, 62.0);
  CHECK(guest->world().lead().leadFrames() == 0);
}

TEST_CASE("coop lead: a course let go without its award gives the hour back") {
  TestPacks packs;
  MemorySaveStorage storage;
  const auto host = newGame(packs, &storage);
  host->world().shareClock(ClockShare::Host);
  const std::int32_t before = hours(*host);
  host->world().lead().holdForCourse(true);
  run(*host, 5.0);
  CHECK(host->world().lead().leadFrames() > 50 * FramesPerMinute);
  host->world().lead().holdForCourse(false);
  CHECK(host->world().lead().leadFrames() == 0);
  CHECK(hours(*host) == before);
}

TEST_CASE("coop lead: alone nothing changes: a course jumps the clock and leaves no lead") {
  TestPacks packs;
  MemorySaveStorage storage;
  const auto alone = newGame(packs, &storage);
  const std::int64_t start = alone->clock().elapsedFrames();
  alone->world().lead().holdForCourse(true);
  REQUIRE(alone->activities().train(hpCourse()).has_value());
  alone->world().lead().holdForCourse(false);
  CHECK(alone->clock().elapsedFrames() == start + FramesPerHour);
  CHECK(alone->world().lead().leadFrames() == 0);
  alone->world().jumpWorld(30);
  run(*alone, 0.1);
  CHECK(alone->clock().elapsedFrames() < start + FramesPerHour + FramesPerMinute);
}

TEST_CASE("coop lead: a world midnight inside the lead starts the partner's day once") {
  TestPacks packs;
  MemorySaveStorage storage;
  const auto host = newGame(packs, &storage);
  host->world().shareClock(ClockShare::Host);
  static_cast<void>(host->clock().jumpTo(23, 40));
  const std::int32_t days = age(*host);
  // A skipped course at 23:40 takes the partner past midnight; the world gets there later.
  course(*host, 1.0);
  CHECK(age(*host) == days);
  run(*host, 30.0);
  CHECK(age(*host) == days + 1);
  run(*host, 40.0);
  CHECK(host->world().lead().leadFrames() == 0);
  CHECK(age(*host) == days + 1);
  // A whole course over midnight: the day is the world's, counted once.
  static_cast<void>(host->clock().jumpTo(23, 50));
  run(*host, 0.1);
  course(*host, 62.0);
  run(*host, 5.0);
  CHECK(age(*host) == days + 2);
}

TEST_CASE("coop lead: every player busy, the host's world jumps by the smallest lead; a guest "
          "follows it without living it twice") {
  TestPacks packs;
  MemorySaveStorage storage;
  const auto host = newGame(packs, &storage);
  host->world().shareClock(ClockShare::Host);
  const auto guest = newGame(packs, &storage);
  guest->world().shareClock(ClockShare::Guest);
  guest->world().hearWorldClock(host->world().worldTime());
  run(*guest, 0.1);
  host->world().lead().holdForCourse(true);
  guest->world().lead().holdForCourse(true);
  for (double passed = 0.0; passed < 2.0; passed += Tick) {
    host->tick(Tick);
    guest->world().hearWorldClock(host->world().worldTime());
    guest->tick(Tick);
  }
  REQUIRE(host->activities().train(hpCourse()).has_value());
  REQUIRE(guest->activities().train(hpCourse()).has_value());
  host->world().lead().holdForCourse(false);
  guest->world().lead().holdForCourse(false);
  const std::int32_t hostHours = hours(*host);
  const std::int32_t guestHours = hours(*guest);
  const std::int32_t jump =
      std::min(host->world().lead().leadMinutes(), guest->world().lead().leadMinutes());
  REQUIRE(jump > 50);
  const std::int64_t before = host->clock().elapsedFrames();
  host->world().jumpWorld(jump);
  host->tick(Tick);
  CHECK(host->clock().elapsedFrames() >= before + (jump * FramesPerMinute));
  CHECK(host->world().lead().leadMinutes() <= 1);
  guest->world().hearWorldClock(host->world().worldTime());
  guest->tick(Tick);
  CHECK(std::abs(guest->clock().elapsedFrames() - host->clock().elapsedFrames()) <= 2);
  CHECK(guest->world().lead().leadMinutes() <= 1);
  CHECK(hours(*host) == hostHours);
  CHECK(hours(*guest) == guestHours);
}

TEST_CASE("coop lead: two and four players, several world days of whole, skipped and batched "
          "courses: partner hours are world hours plus the lead, days are the world's") {
  for (const std::size_t players : {std::size_t{2}, std::size_t{4}}) {
    CAPTURE(players);
    TestPacks packs;
    MemorySaveStorage storage;
    std::vector<std::unique_ptr<GameSession>> games;
    for (std::size_t index = 0; index < players; ++index) {
      games.push_back(newGame(packs, &storage));
      games.back()->world().shareClock(index == 0 ? ClockShare::Host : ClockShare::Guest);
    }
    GameSession& host = *games.front();
    const std::int64_t start = host.clock().elapsedFrames();
    std::vector<std::int32_t> startHours;
    std::vector<std::int32_t> startAge;
    for (const auto& game : games) {
      startHours.push_back(hours(*game));
      startAge.push_back(age(*game));
    }
    std::mt19937 random{static_cast<std::uint32_t>(players) * 31U};
    std::uniform_int_distribution<int> pick{0, 3};
    std::vector<int> sessions(players, 0);
    // Two world days in steps of about a minute of real time.
    while (host.clock().elapsedFrames() - start < 2 * FramesPerDay) {
      for (std::size_t index = 0; index < players; ++index) {
        GameSession* leader = index > 0 ? &host : nullptr;
        sessions.at(index) += playSomeCourses(*games.at(index), leader, random, pick);
      }
      runWorldMinute(games);
    }
    const std::int64_t world = host.clock().elapsedFrames();
    const std::int64_t worldDays = (world / FramesPerDay) - (start / FramesPerDay);
    for (std::size_t index = 0; index < players; ++index) {
      CAPTURE(index);
      const GameSession& game = *games.at(index);
      const std::int64_t partnerTime = world + game.world().lead().leadFrames();
      const std::int64_t expected = (partnerTime / FramesPerHour) - (start / FramesPerHour);
      CHECK(sessions.at(index) > 3);
      CHECK(game.world().lead().leadMinutes() <= 180);
      CHECK(std::abs(hours(game) - startHours.at(index) - expected) <= 1);
      CHECK(age(game) - startAge.at(index) == worldDays);
    }
  }
}
