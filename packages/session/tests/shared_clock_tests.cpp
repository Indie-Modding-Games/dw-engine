#include <GameSession.hpp>
#include <SessionActivities.hpp>
#include <SaveStorage.hpp>
#include <SessionSharedClock.hpp>

#include <doctest/doctest.h>

#include <array>
#include <cstdint>
#include <cstdlib>
#include <memory>
#include <optional>

#include "session_fixture.hpp"

// apps/docs/architecture/coop-training.md: one clock for the whole co-op world, the host's; a
// training session costs its partner an hour and never moves it.
using dwe::game::save::MemorySaveStorage;
using dwe::session::ClockFollow;
using dwe::session::ClockShare;
using dwe::session::GameSession;
using dwe::session::WorldClockFollower;
using dwe::session::WorldClockTeller;
using dwe::session::WorldTime;
using dwe::session::testing::newGame;
using dwe::session::testing::TestPacks;
using dwe::session::testing::Tick;

namespace {

constexpr double FramesPerSecond = 20.0;
constexpr std::int64_t FramesPerMinute = 20;
constexpr std::int64_t FramesPerHour = FramesPerMinute * 60;
// 8:00 of the first day, a new game's start.
constexpr std::int64_t Start = 8 * FramesPerHour;

dwe::game::partner::TrainingRequest hpCourse() {
  return {.place = "trn", .course = "hp"};
}

void run(GameSession& session, double seconds) {
  for (double passed = 0.0; passed < seconds; passed += Tick) {
    session.tick(Tick);
  }
}

} // namespace

TEST_CASE("coop clock: a guest follows the world's clock, plays a small gap, skips whole hours") {
  WorldClockFollower follower;
  CHECK_FALSE(follower.worldFrames(FramesPerSecond));
  CHECK(follower.follow(Start, FramesPerSecond, FramesPerMinute) == ClockFollow{});
  follower.hear({.elapsedFrames = Start + 30, .running = true, .speed = 1.0});
  CHECK(follower.follow(Start, FramesPerSecond, FramesPerMinute) ==
        ClockFollow{.frames = 30, .skippedHours = 0, .backTo = std::nullopt});
  // The host slept: three whole hours and a bit.
  follower.hear({.elapsedFrames = Start + (3 * FramesPerHour) + 7, .running = true, .speed = 1.0});
  CHECK(follower.follow(Start, FramesPerSecond, FramesPerMinute) ==
        ClockFollow{.frames = 7, .skippedHours = 3, .backTo = std::nullopt});
}

TEST_CASE("coop clock: the world runs on between words at the host's speed, at most two seconds, "
          "and stands while the host's clock stands") {
  WorldClockFollower follower;
  follower.hear({.elapsedFrames = Start, .running = true, .speed = 1.0});
  follower.pass(0.5);
  CHECK(follower.worldFrames(FramesPerSecond) == Start + 10);
  follower.pass(10.0);
  CHECK(follower.worldFrames(FramesPerSecond) == Start + 40);
  follower.hear({.elapsedFrames = Start + 40, .running = false, .speed = 1.0});
  follower.pass(5.0);
  CHECK(follower.worldFrames(FramesPerSecond) == Start + 40);
  follower.hear({.elapsedFrames = Start, .running = true, .speed = 60.0});
  follower.pass(1.0);
  CHECK(follower.worldFrames(FramesPerSecond) == Start + FramesPerHour);
}

TEST_CASE("coop clock: a guest a little ahead waits; far ahead (its own time skip) goes back") {
  WorldClockFollower follower;
  follower.hear({.elapsedFrames = Start, .running = false, .speed = 1.0});
  CHECK(follower.follow(Start + 30, FramesPerSecond, FramesPerMinute) == ClockFollow{});
  CHECK(follower.follow(Start + FramesPerHour, FramesPerSecond, FramesPerMinute) ==
        ClockFollow{.frames = 0, .skippedHours = 0, .backTo = Start});
}

TEST_CASE("coop clock: the host tells its clock at once, then about once a second, and at once "
          "when it stops or jumps") {
  WorldClockTeller teller;
  WorldTime now{.elapsedFrames = Start, .running = true, .speed = 1.0};
  CHECK(teller.due(now, Tick, FramesPerSecond));
  now.elapsedFrames += 1;
  CHECK_FALSE(teller.due(now, 0.05, FramesPerSecond));
  now.running = false;
  CHECK(teller.due(now, Tick, FramesPerSecond));
  CHECK_FALSE(teller.due(now, 0.5, FramesPerSecond));
  CHECK(teller.due(now, 0.5, FramesPerSecond));
  now.elapsedFrames += FramesPerHour;
  CHECK(teller.due(now, Tick, FramesPerSecond));
  teller.tellAgain();
  CHECK(teller.due(now, Tick, FramesPerSecond));
}

TEST_CASE("coop clock: alone, a session moves the clock an hour, as the original") {
  TestPacks packs;
  MemorySaveStorage storage;
  const auto session = newGame(packs, &storage);
  const std::int64_t before = session->clock().elapsedFrames();
  REQUIRE(session->activities().train(hpCourse()).has_value());
  CHECK(session->clock().elapsedFrames() == before + FramesPerHour);
}

TEST_CASE(
    "coop clock: in co-op a session costs its partner the hour and leaves the world's clock") {
  TestPacks packs;
  MemorySaveStorage storage;
  for (const ClockShare share : {ClockShare::Host, ClockShare::Guest}) {
    CAPTURE(static_cast<int>(share));
    const auto session = newGame(packs, &storage);
    session->world().shareClock(share);
    const std::int64_t before = session->clock().elapsedFrames();
    const std::int32_t hours = session->partner().state().evolution.hours;
    REQUIRE(session->activities().train(hpCourse()).has_value());
    CHECK(session->clock().elapsedFrames() == before);
    CHECK(session->partner().state().evolution.hours == hours + 1);
  }
}

TEST_CASE("coop clock: four players training at once never move the world's clock more than its "
          "own time") {
  TestPacks packs;
  MemorySaveStorage storage;
  const auto host = newGame(packs, &storage);
  host->world().shareClock(ClockShare::Host);
  std::array<std::unique_ptr<GameSession>, 3> guests{
      newGame(packs, &storage), newGame(packs, &storage), newGame(packs, &storage)};
  for (auto& guest : guests) {
    guest->world().shareClock(ClockShare::Guest);
  }
  const std::int64_t before = host->clock().elapsedFrames();
  // Ten seconds of play; every player trains a session each second.
  for (int second = 0; second < 10; ++second) {
    REQUIRE(host->activities().train(hpCourse()).has_value());
    for (auto& guest : guests) {
      REQUIRE(guest->activities().train(hpCourse()).has_value());
    }
    for (double passed = 0.0; passed < 1.0; passed += Tick) {
      host->tick(Tick);
      for (auto& guest : guests) {
        guest->world().hearWorldClock(host->world().worldTime());
        guest->tick(Tick);
      }
    }
  }
  // Ten real seconds are ten game minutes, whatever the forty sessions.
  const std::int64_t ran = host->clock().elapsedFrames() - before;
  CHECK(ran >= 10 * FramesPerMinute - 2);
  CHECK(ran <= 10 * FramesPerMinute + 2);
  for (auto& guest : guests) {
    CHECK(std::abs(guest->clock().elapsedFrames() - host->clock().elapsedFrames()) <= 2);
    CHECK(guest->partner().state().evolution.hours == host->partner().state().evolution.hours);
  }
}

TEST_CASE("coop clock: in co-op the course's partner waits for its hour while the world runs on") {
  TestPacks packs;
  MemorySaveStorage storage;
  const auto host = newGame(packs, &storage);
  host->world().shareClock(ClockShare::Host);
  const auto alone = newGame(packs, &storage);
  host->world().lead().holdForCourse(true);
  const std::int64_t before = host->clock().elapsedFrames();
  const std::int32_t food = host->partner().state().hunger.foodLevel;
  run(*host, 30.0);
  run(*alone, 30.0);
  // The world's clock ran the course's thirty seconds; the partner lived none of them.
  CHECK(host->clock().elapsedFrames() >= before + (29 * FramesPerMinute));
  CHECK(host->partner().state().hunger.foodLevel == food);
  CHECK(alone->partner().state().hunger.foodLevel < food);
  host->world().lead().holdForCourse(false);
  run(*host, 5.0);
  CHECK(host->partner().state().hunger.foodLevel < food);
}

TEST_CASE("coop clock: a guest's own skip goes back to the world's time and is not lived twice") {
  TestPacks packs;
  MemorySaveStorage storage;
  const auto guest = newGame(packs, &storage);
  guest->world().shareClock(ClockShare::Guest);
  const std::int64_t world = guest->clock().elapsedFrames();
  guest->world().hearWorldClock({.elapsedFrames = world, .running = true, .speed = 1.0});
  // Its own skip (a sleep, a solo battle's time) puts its clock two hours ahead; its partner paid
  // for them already.
  static_cast<void>(guest->clock().jumpTo(10, 0));
  guest->partner().skipHours(2, guest->clock());
  const std::int32_t hours = guest->partner().state().evolution.hours;
  guest->tick(Tick);
  CHECK(guest->clock().elapsedFrames() <= world + 1);
  // The world plays on through those two hours: the partner does not live them again.
  for (int minute = 0; minute <= 120; minute += 2) {
    guest->world().hearWorldClock(
        {.elapsedFrames = world + (minute * FramesPerMinute), .running = true, .speed = 1.0});
    run(*guest, 0.1);
  }
  CHECK(guest->partner().state().evolution.hours == hours);
  // Past them it lives the world's hours again.
  guest->world().hearWorldClock({.elapsedFrames = world + (2 * FramesPerHour) + FramesPerHour,
                         .running = true,
                         .speed = 1.0});
  run(*guest, 0.1);
  CHECK(guest->partner().state().evolution.hours == hours + 1);
}

TEST_CASE("coop clock: the host slept: a guest skips those hours, as a script's time skip does") {
  TestPacks packs;
  MemorySaveStorage storage;
  const auto guest = newGame(packs, &storage);
  guest->world().shareClock(ClockShare::Guest);
  const std::int64_t world = guest->clock().elapsedFrames();
  guest->world().hearWorldClock({.elapsedFrames = world, .running = true, .speed = 1.0});
  guest->tick(Tick);
  const std::int32_t hours = guest->partner().state().evolution.hours;
  guest->world().hearWorldClock(
      {.elapsedFrames = world + (8 * FramesPerHour), .running = true, .speed = 1.0});
  guest->tick(Tick);
  CHECK(guest->clock().time().hour == 16);
  CHECK(guest->partner().state().evolution.hours == hours + 8);
}

TEST_CASE(
    "coop clock: a guest joining a world days ahead takes its clock, and its partner does not "
    "age for them (#459)") {
  TestPacks packs;
  MemorySaveStorage storage;
  const auto guest = newGame(packs, &storage);
  guest->world().shareClock(ClockShare::Guest);
  const std::int64_t world = guest->clock().elapsedFrames();
  const dwe::game::partner::PartnerState before = guest->partner().state();
  guest->world().hearWorldClock({.elapsedFrames = world + (3 * 24 * FramesPerHour) + (5 * FramesPerHour),
                         .running = true,
                         .speed = 1.0});
  guest->tick(Tick);
  CHECK(guest->clock().time().hour == 13);
  CHECK(guest->clock().elapsedFrames() >= world + (3 * 24 * FramesPerHour));
  const auto& after = guest->partner().state();
  CHECK(after.life.age == before.life.age);
  CHECK(after.life.remainingLifetime == before.life.remainingLifetime);
  CHECK(after.evolution.hours == before.evolution.hours);
  // From there it lives the world's hours as they pass.
  guest->world().hearWorldClock({.elapsedFrames = world + (3 * 24 * FramesPerHour) + (6 * FramesPerHour),
                         .running = true,
                         .speed = 1.0});
  run(*guest, 0.1);
  CHECK(guest->partner().state().evolution.hours == before.evolution.hours + 1);
}

TEST_CASE("coop clock: partners of different ages each age on their own counters through the "
          "world's day (#459)") {
  TestPacks packs;
  MemorySaveStorage hostStorage;
  MemorySaveStorage guestStorage;
  const auto host = newGame(packs, &hostStorage);
  const auto guest = newGame(packs, &guestStorage);
  host->world().shareClock(ClockShare::Host);
  guest->world().shareClock(ClockShare::Guest);
  host->partner().skipHours(3 * 24, host->clock());
  host->clock().setSpeed(60.0);
  const dwe::game::partner::PartnerState hostBefore = host->partner().state();
  const dwe::game::partner::PartnerState guestBefore = guest->partner().state();
  REQUIRE(hostBefore.life.age == guestBefore.life.age + 3);
  const std::int64_t world = host->clock().elapsedFrames();
  while (host->clock().elapsedFrames() < world + (24 * FramesPerHour)) {
    host->tick(Tick);
    guest->world().hearWorldClock(host->world().worldTime());
    guest->tick(Tick);
  }
  const auto& hostAfter = host->partner().state();
  const auto& guestAfter = guest->partner().state();
  CHECK(hostAfter.life.age == hostBefore.life.age + 1);
  CHECK(guestAfter.life.age == guestBefore.life.age + 1);
  CHECK(hostAfter.evolution.hours - hostBefore.evolution.hours ==
        guestAfter.evolution.hours - guestBefore.evolution.hours);
  CHECK(hostBefore.life.remainingLifetime - hostAfter.life.remainingLifetime >= 24);
  CHECK(guestBefore.life.remainingLifetime - guestAfter.life.remainingLifetime >= 24);
  CHECK(guestAfter.evolution.hours >= guestBefore.evolution.hours + 23);
}

TEST_CASE("coop clock: a guest's sleep waits for the world's morning; it neither goes back to the "
          "night nor lives the night twice (#424)") {
  TestPacks packs;
  MemorySaveStorage storage;
  const auto guest = newGame(packs, &storage);
  const auto& sleep = guest->partner().state().sleep;
  static_cast<void>(guest->clock().jumpTo(sleep.sleepyHour, sleep.sleepyMinute));
  run(*guest, 0.2);
  REQUIRE(guest->partner().canSleep());
  guest->world().shareClock(ClockShare::Guest);
  const std::int64_t night = guest->clock().elapsedFrames();
  guest->world().hearWorldClock({.elapsedFrames = night, .running = true, .speed = 1.0});
  CHECK_FALSE(guest->world().aheadOfWorld());

  REQUIRE(guest->activities().fallAsleep({}));
  const std::int64_t morning = guest->clock().elapsedFrames();
  REQUIRE(morning > night + FramesPerHour);
  CHECK(guest->world().aheadOfWorld());
  const std::int32_t hours = guest->partner().state().evolution.hours;
  const std::int32_t age = guest->partner().state().life.age;

  // The world's clock reaches the partner's morning while it sleeps.
  for (std::int64_t world = night; world < morning - FramesPerMinute; world += FramesPerHour) {
    guest->world().hearWorldClock({.elapsedFrames = world, .running = true, .speed = 1.0});
    CHECK(guest->world().aheadOfWorld());
  }
  guest->world().hearWorldClock(
      {.elapsedFrames = morning - FramesPerMinute, .running = true, .speed = 1.0});
  CHECK_FALSE(guest->world().aheadOfWorld());
  guest->activities().wakeUp();
  run(*guest, 0.5);
  CHECK(guest->clock().elapsedFrames() >= morning);
  CHECK(guest->partner().state().evolution.hours == hours);
  CHECK(guest->partner().state().life.age == age);
}

namespace {

struct Night {
  std::unique_ptr<GameSession> guest;
  std::int64_t start = 0;
  std::int64_t morning = 0;
  std::int32_t hpBefore = 0;
  std::int32_t hpRested = 0;
};

// A guest put to bed hurt at its sleepy hour, its clock at the world's.
Night hurtGuestAsleep(TestPacks& packs, MemorySaveStorage& storage) {
  Night night{.guest = newGame(packs, &storage)};
  GameSession& guest = *night.guest;
  const auto& sleep = guest.partner().state().sleep;
  static_cast<void>(guest.clock().jumpTo(sleep.sleepyHour, sleep.sleepyMinute));
  run(guest, 0.2);
  dwe::game::partner::PartnerState hurt = guest.partner().state();
  hurt.stats.currentHp = 1;
  REQUIRE(guest.partner().restore(hurt).has_value());
  REQUIRE(guest.partner().canSleep());
  guest.world().shareClock(ClockShare::Guest);
  night.start = guest.clock().elapsedFrames();
  guest.world().hearWorldClock({.elapsedFrames = night.start, .running = true, .speed = 1.0});
  night.hpBefore = guest.partner().state().stats.currentHp;
  REQUIRE(guest.activities().fallAsleep({}));
  night.morning = guest.clock().elapsedFrames();
  night.hpRested = guest.partner().state().stats.currentHp;
  REQUIRE(night.hpRested > night.hpBefore + 100);
  return night;
}

} // namespace

TEST_CASE("coop clock: a guest that wakes early keeps only the rest of the night it slept (#448)") {
  TestPacks packs;
  MemorySaveStorage storage;
  Night night = hurtGuestAsleep(packs, storage);
  GameSession& guest = *night.guest;
  const std::int64_t half = night.start + ((night.morning - night.start) / 2);
  guest.world().hearWorldClock({.elapsedFrames = half, .running = true, .speed = 1.0});
  REQUIRE(guest.world().aheadOfWorld());
  guest.activities().wakeEarly();
  guest.activities().wakeUp();
  const std::int32_t healed = guest.partner().state().stats.currentHp - night.hpBefore;
  const std::int32_t full = night.hpRested - night.hpBefore;
  CHECK(healed >= (full / 2) - 1);
  CHECK(healed <= (full / 2) + 1);
}

TEST_CASE("coop clock: a guest woken at once keeps none of the night's rest; at the world's "
          "morning all of it (#448)") {
  TestPacks packs;
  MemorySaveStorage storage;
  {
    Night night = hurtGuestAsleep(packs, storage);
    night.guest->activities().wakeEarly();
    night.guest->activities().wakeUp();
    CHECK(night.guest->partner().state().stats.currentHp == night.hpBefore);
  }
  {
    Night night = hurtGuestAsleep(packs, storage);
    night.guest->world().hearWorldClock(
        {.elapsedFrames = night.morning - FramesPerMinute, .running = true, .speed = 1.0});
    night.guest->activities().wakeEarly();
    night.guest->activities().wakeUp();
    CHECK(night.guest->partner().state().stats.currentHp == night.hpRested);
  }
}

TEST_CASE("coop clock: a guest that goes back to bed after a battle rests again (#454)") {
  TestPacks packs;
  MemorySaveStorage storage;
  Night night = hurtGuestAsleep(packs, storage);
  GameSession& guest = *night.guest;
  // Woken at once by a battle: the world's night goes on and the guest's clock goes back to it.
  guest.activities().wakeEarly();
  guest.activities().wakeUp();
  guest.world().hearWorldClock({.elapsedFrames = night.start, .running = true, .speed = 1.0});
  run(guest, 0.5);
  REQUIRE_FALSE(guest.world().aheadOfWorld());
  CHECK(guest.clock().elapsedFrames() < night.morning);
  dwe::game::partner::PartnerState hurt = guest.partner().state();
  hurt.stats.currentHp = 1;
  REQUIRE(guest.partner().restore(hurt).has_value());
  REQUIRE(guest.activities().canSleep());
  REQUIRE(guest.activities().fallAsleep({}));
  CHECK(guest.partner().state().stats.currentHp > night.hpBefore + 100);
  CHECK(guest.clock().elapsedFrames() >= night.morning - FramesPerHour);
  // Slept through to the world's morning this time, the rest stays.
  guest.world().hearWorldClock(
      {.elapsedFrames = guest.clock().elapsedFrames(), .running = true, .speed = 1.0});
  const std::int32_t rested = guest.partner().state().stats.currentHp;
  guest.activities().wakeEarly();
  guest.activities().wakeUp();
  CHECK(guest.partner().state().stats.currentHp == rested);
}

TEST_CASE("coop clock: a guest asleep ahead of the world knows how long it still waits (#424)") {
  WorldClockFollower follower;
  CHECK_FALSE(follower.waitSeconds(Start, FramesPerSecond, FramesPerMinute));
  follower.hear({.elapsedFrames = Start, .running = true, .speed = 1.0});
  const std::int64_t waits = WorldClockFollower::BackAfterMinutes * FramesPerMinute;
  CHECK(follower.waitSeconds(Start, FramesPerSecond, FramesPerMinute) == 0.0);
  CHECK(follower.waitSeconds(Start + waits + 200, FramesPerSecond, FramesPerMinute) == 10.0);
  follower.hear({.elapsedFrames = Start, .running = true, .speed = 2.0});
  CHECK(follower.waitSeconds(Start + waits + 200, FramesPerSecond, FramesPerMinute) == 5.0);
  follower.hear({.elapsedFrames = Start, .running = false, .speed = 1.0});
  CHECK_FALSE(follower.waitSeconds(Start + waits + 200, FramesPerSecond, FramesPerMinute));
}

TEST_CASE("coop clock: a guest's clock taking the world's time in one step is told once") {
  TestPacks packs;
  MemorySaveStorage storage;
  const auto guest = newGame(packs, &storage);
  guest->world().shareClock(ClockShare::Guest);
  const std::int64_t world = guest->clock().elapsedFrames();
  guest->tick(Tick);
  CHECK_FALSE(guest->world().takeWorldJump());
  guest->world().hearWorldClock(
      {.elapsedFrames = world + (11 * FramesPerHour), .running = true, .speed = 1.0});
  guest->tick(Tick);
  CHECK(guest->clock().time().hour == 19);
  CHECK(guest->world().takeWorldJump());
  CHECK_FALSE(guest->world().takeWorldJump());
  guest->world().hearWorldClock(
      {.elapsedFrames = world + (11 * FramesPerHour) + 10, .running = true, .speed = 1.0});
  guest->tick(Tick);
  CHECK_FALSE(guest->world().takeWorldJump());
  guest->world().hearWorldClock(
      {.elapsedFrames = world + (14 * FramesPerHour), .running = true, .speed = 1.0});
  guest->tick(Tick);
  CHECK(guest->world().takeWorldJump());
}
