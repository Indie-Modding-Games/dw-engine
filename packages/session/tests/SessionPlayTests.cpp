#include <GameSession.hpp>
#include <PartnerState.hpp>
#include <PartnerView.hpp>

#include <doctest/doctest.h>

#include <cstdint>
#include <memory>

#include "SessionRig.hpp"
#include "session_fixture.hpp"

using dwe::game::partner::PartnerState;
using dwe::session::testing::careFor;
using dwe::session::testing::newGame;
using dwe::session::testing::SixtyGameHoursPerSecond;
using dwe::session::testing::TestPacks;
using dwe::session::testing::Tick;
using dwe::session::testing::session_rig::SecondsPerGameDay;

namespace {

// A new game whose partner was cared for half a game day.
std::unique_ptr<dwe::session::GameSession> caredForHalfADay(const TestPacks& packs) {
  auto session = newGame(packs, nullptr);
  session->clock().setSpeed(SixtyGameHoursPerSecond);
  careFor(*session, SecondsPerGameDay / 2.0);
  return session;
}

// The partner cared for half a game day and the partner view of it.
struct CaredPartner {
  TestPacks packs;
  std::unique_ptr<dwe::session::GameSession> session = caredForHalfADay(packs);
  dwe::session::PartnerView view = session->care().partnerView();
  const PartnerState& state = session->partner().state();
};

} // namespace

TEST_CASE("the same seed plays the same partner; a new game starts it again") {
  const TestPacks packs;
  const auto first = newGame(packs, nullptr, 11);
  const auto second = newGame(packs, nullptr, 11);
  first->clock().setSpeed(SixtyGameHoursPerSecond);
  second->clock().setSpeed(SixtyGameHoursPerSecond);
  careFor(*first, SecondsPerGameDay);
  careFor(*second, SecondsPerGameDay);
  CHECK(first->partner().state() == second->partner().state());
  CHECK(first->partner().random().state() == second->partner().random().state());

  REQUIRE(first->startNewGame().has_value());
  const auto fresh = newGame(packs, nullptr, 11);
  CHECK(first->partner().state() == fresh->partner().state());
  CHECK(first->clock().elapsedFrames() == fresh->clock().elapsedFrames());
  CHECK(first->clock().speed() == doctest::Approx(SixtyGameHoursPerSecond));
}

TEST_CASE("a tuned value reaches the running session") {
  const TestPacks packs;
  const auto session = newGame(packs, nullptr);
  CHECK(session->rules().sessionRules().tamer.levelMax == 10);
  REQUIRE(session->rules().store().setValue("tamer", "level_max", "5").has_value());
  session->tick(Tick);
  CHECK(session->rules().sessionRules().tamer.levelMax == 5);
  // A value the session cannot use is refused and nothing changes.
  CHECK_FALSE(session->rules().store().setValue("tamer", "level_max", "-1").has_value());
  CHECK(session->rules().sessionRules().tamer.levelMax == 5);
}

TEST_CASE_FIXTURE(CaredPartner,
                  "the partner view shows the partner's state within the care limits") {
  CHECK(view.species == state.species);
  CHECK(view.alive);
  CHECK(view.meters.happiness.value == state.mood.happiness);
  CHECK(view.meters.happiness.min == session->rules().partnerRules().care.limits.happinessMin);
  CHECK(view.meters.happiness.fill() >= 0.0F);
  CHECK(view.meters.happiness.fill() <= 1.0F);
  CHECK(view.meters.energy.max > 0);
  CHECK(view.meters.virusBar.max == session->rules().partnerRules().care.toilet.virusBarLimit);
}

TEST_CASE_FIXTURE(
    CaredPartner,
    "the partner view carries the lifetime, the counters and the sleep schedule it lives by") {
  // Half a day of care moves the counters, so the view cannot be passing the defaults.
  CHECK(state.evolution.hours > 0);
  CHECK(view.lifetimeHoursLeft == state.life.remainingLifetime);
  CHECK(view.record.evolutionHours == state.evolution.hours);
  CHECK(view.record.careMistakes == state.evolution.careMistakes);
  CHECK(view.record.battles == state.evolution.battles);
  CHECK(view.schedule.wakeHour == state.sleep.wakeHour);
  CHECK(view.schedule.wakeMinute == state.sleep.wakeMinute);
  CHECK(view.schedule.sleepyHour == state.sleep.sleepyHour);
  CHECK(view.schedule.sleepyMinute == state.sleep.sleepyMinute);
}

TEST_CASE(
    "play time counts the ticks the game gives it, apart from the field's, and stops at 999:59") {
  // clock.c: tickPlaytime: every frame of the game loop, the menus and battles included, not the
  // field's game time; PLAYTIME_HOURS stops at 999 with the minutes held at 59.
  const TestPacks packs;
  const auto session = newGame(packs, nullptr);
  CHECK(session->progress().playSeconds() == doctest::Approx(0.0));
  session->tick(Tick);
  CHECK(session->progress().playSeconds() == doctest::Approx(0.0));
  constexpr double Minute = 60.0;
  session->progress().countPlayTime(Minute);
  CHECK(session->progress().playSeconds() == doctest::Approx(Minute));
  constexpr double Hour = 3600.0;
  constexpr double ThousandHours = 1000.0 * Hour;
  session->progress().countPlayTime(ThousandHours);
  const auto shown = static_cast<std::int64_t>(session->progress().playSeconds());
  CHECK(shown / static_cast<std::int64_t>(Hour) == 999);
  CHECK(shown % static_cast<std::int64_t>(Hour) / static_cast<std::int64_t>(Minute) == 59);
}
