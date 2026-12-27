#include <GameSession.hpp>
#include <PartnerEvents.hpp>
#include <SaveStorage.hpp>
#include <SessionDateJump.hpp>
#include <SessionSharedClock.hpp>

#include <doctest/doctest.h>

#include <algorithm>
#include <cstdint>
#include <format>
#include <string_view>

#include "session_fixture.hpp"

// The developer menu's jumps of the calendar (docs/modules/apps/game.md, «Developer tools»).
using dwe::game::partner::Condition;
using dwe::game::partner::EventKind;
using dwe::game::save::MemorySaveStorage;
using dwe::ruleset::GameTime;
using dwe::session::ClockShare;
using dwe::session::GameSession;
using dwe::session::jumpToDate;
using dwe::session::readDateJump;
using dwe::session::testing::CareTick;
using dwe::session::testing::newGame;
using dwe::session::testing::TestPacks;

namespace {

void jump(GameSession& session, std::string_view text) {
  const auto read = readDateJump(text, session.clock());
  REQUIRE(read.has_value());
  REQUIRE(jumpToDate(session, *read).has_value());
}

std::int32_t newDays(GameSession& session) {
  std::int32_t days = 0;
  for (const auto& event : session.care().takePartnerEvents()) {
    days += event.kind == EventKind::NewDay ? event.value : 0;
  }
  return days;
}

} // namespace

TEST_CASE("date jump: days, hours and a date move the clock and keep the time of day") {
  const TestPacks packs;
  MemorySaveStorage storage;
  const auto session = newGame(packs, &storage);
  const GameTime start = session->clock().time();
  const std::int32_t year = session->clock().rules().daysPerYear;

  jump(*session, "days 5");
  CHECK(session->clock().time().day == start.day + 5);
  CHECK(session->clock().time().hour == start.hour);
  jump(*session, "days -2");
  CHECK(session->clock().time().day == start.day + 3);
  jump(*session, "to 2 7");
  CHECK(session->clock().time().year == 1);
  CHECK(session->clock().time().day == 6);
  CHECK(session->clock().time().hour == start.hour);
  jump(*session, "hour 21");
  CHECK(session->clock().time().day == 6);
  CHECK(session->clock().time().hour == 21);
  jump(*session, "hours 4");
  CHECK(session->clock().time().day == 7);
  CHECK(session->clock().time().hour == 1);
  jump(*session, "to 1 1");
  CHECK(session->clock().time().year == 0);
  CHECK(session->clock().time().day == 0);
  CHECK(year > 0);
}

TEST_CASE("date jump: the world starts its new days and the partner stays as it was") {
  const TestPacks packs;
  MemorySaveStorage storage;
  const auto session = newGame(packs, &storage);
  (void)session->care().takePartnerEvents();
  const auto before = session->partner().state();

  jump(*session, "days 20");
  CHECK(newDays(*session) == 20);
  const auto& after = session->partner().state();
  CHECK(after.life == before.life);
  CHECK(after.hunger == before.hunger);
  CHECK(after.toilet == before.toilet);
  CHECK(after.mood == before.mood);
  CHECK(after.evolution == before.evolution);

  jump(*session, "hours 1");
  CHECK(newDays(*session) == 0);
  jump(*session, "days -3");
  CHECK(newDays(*session) == 1);
}

TEST_CASE("date jump: a sleepy partner taken to another hour has not missed its sleep") {
  const TestPacks packs;
  MemorySaveStorage storage;
  const auto session = newGame(packs, &storage);
  const auto sleepy = [&session] {
    return session->partner().state().conditions.has(Condition::Sleepy);
  };
  const auto toHour = [&session](std::int32_t hour) {
    jump(*session, std::format("hour {}", hour));
    session->tick(CareTick);
  };
  const auto before = session->partner().state();
  const std::int32_t bedtime = before.sleep.sleepyHour;
  const std::int32_t noon = 12;

  toHour(bedtime);
  CHECK(sleepy());
  toHour(noon);
  CHECK_FALSE(sleepy());
  CHECK(session->partner().state().evolution.careMistakes == before.evolution.careMistakes);
  CHECK(session->partner().state().sleep.sleepyHour == bedtime);
  toHour(bedtime);
  CHECK(sleepy());
  jump(*session, "days 1");
  session->tick(CareTick);
  CHECK(sleepy());
  CHECK(session->partner().state().evolution.careMistakes == before.evolution.careMistakes);
}

TEST_CASE("date jump: a partner that ages lives the hours, only forwards") {
  const TestPacks packs;
  MemorySaveStorage storage;
  const auto session = newGame(packs, &storage);
  (void)session->care().takePartnerEvents();
  const std::int32_t age = session->partner().state().life.age;
  const std::int32_t hours = session->partner().state().evolution.hours;

  jump(*session, "days 2 ages");
  CHECK(session->partner().state().life.age == age + 2);
  CHECK(session->partner().state().evolution.hours == hours + 48);
  CHECK(newDays(*session) == 2);

  const auto back = readDateJump("days -1 ages", session->clock());
  REQUIRE(back.has_value());
  CHECK_FALSE(jumpToDate(*session, *back).has_value());
  CHECK(session->partner().state().life.age == age + 2);
}

TEST_CASE("date jump: what is no date is refused, and so is a clock shared with others") {
  const TestPacks packs;
  MemorySaveStorage storage;
  const auto session = newGame(packs, &storage);
  for (const std::string_view text :
       {"", "days", "days x", "days 1 2", "hour 24", "hour -1", "to 1", "to 0 1", "to 1 0",
        "to 1 9999", "to 1 1 1 ages", "week 1", "days -1", "days 99999", "ages"}) {
    CAPTURE(text);
    CHECK_FALSE(readDateJump(text, session->clock()).has_value());
  }
  const auto tomorrow = readDateJump("days 1", session->clock());
  REQUIRE(tomorrow.has_value());
  for (const ClockShare share : {ClockShare::Host, ClockShare::Guest}) {
    session->world().shareClock(share);
    CHECK_FALSE(dwe::session::canJumpToDate(*session));
    const auto frames = session->clock().elapsedFrames();
    CHECK_FALSE(jumpToDate(*session, *tomorrow).has_value());
    CHECK(session->clock().elapsedFrames() == frames);
  }
}
