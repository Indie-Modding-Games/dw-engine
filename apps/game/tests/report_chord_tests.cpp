// The bug report's gesture: Select and Start held together for a second
// (apps/game/src/report_chord.hpp).

#include <doctest/doctest.h>

#include "report_chord.hpp"

namespace dwe::app {
namespace {

constexpr double Tick = 1.0 / 60.0;

// Plays a script of ticks into a chord and keeps what came out.
struct Run {
  ReportChord chord;
  bool select = false;
  bool start = false;
  int reports = 0;
  bool selectDown = false;
  bool startDown = false;

  void step(bool selectPressed, bool startPressed, bool enabled = true) {
    const ReportChord::Step out =
        chord.tick(enabled, selectPressed, startPressed, selectDown, startDown, Tick);
    select = select || out.select;
    start = start || out.start;
    reports += out.report ? 1 : 0;
  }
  void press(bool selectButton, bool startButton) {
    selectDown = selectDown || selectButton;
    startDown = startDown || startButton;
    step(selectButton, startButton);
  }
  void release(bool selectButton, bool startButton) {
    selectDown = selectDown && !selectButton;
    startDown = startDown && !startButton;
    step(false, false);
  }
  void wait(double seconds) {
    for (int i = 0; i < static_cast<int>(seconds / Tick) + 1; ++i) {
      step(false, false);
    }
  }
};

} // namespace

TEST_CASE("a lone Select press passes on after the short wait, not before") {
  Run run;
  run.press(true, false);
  run.release(true, false);
  CHECK_FALSE(run.select);
  run.wait(ReportChord::GraceSeconds + 0.05);
  CHECK(run.select);
  CHECK_FALSE(run.start);
  CHECK(run.reports == 0);
}

TEST_CASE("a lone Start press passes on after the short wait") {
  Run run;
  run.press(false, true);
  run.release(false, true);
  run.wait(ReportChord::GraceSeconds + 0.05);
  CHECK(run.start);
  CHECK_FALSE(run.select);
}

TEST_CASE("Select held alone still passes on once") {
  Run run;
  run.press(true, false);
  int passed = 0;
  for (int i = 0; i < 120; ++i) {
    const auto out = run.chord.tick(true, false, false, true, false, Tick);
    passed += out.select ? 1 : 0;
  }
  CHECK(passed == 1);
}

TEST_CASE("both held for a second ask for the report once and open no menu") {
  Run run;
  run.press(true, false);
  run.wait(0.05);
  run.press(false, true);
  run.wait(ReportChord::HoldSeconds + 0.2);
  CHECK(run.reports == 1);
  CHECK_FALSE(run.select);
  CHECK_FALSE(run.start);
  // Holding on does not ask again.
  run.wait(2.0);
  CHECK(run.reports == 1);
  // Letting go of both does not open anything either.
  run.release(true, true);
  run.wait(0.5);
  CHECK_FALSE(run.select);
  CHECK_FALSE(run.start);
}

TEST_CASE("both pressed on the same tick are a gesture too") {
  Run run;
  run.press(true, true);
  run.wait(ReportChord::HoldSeconds + 0.1);
  CHECK(run.reports == 1);
  CHECK_FALSE(run.select);
  CHECK_FALSE(run.start);
}

TEST_CASE("both held for less than a second ask for nothing and open nothing") {
  Run run;
  run.press(true, true);
  run.wait(0.5);
  run.release(true, true);
  run.wait(0.5);
  CHECK(run.reports == 0);
  CHECK_FALSE(run.select);
  CHECK_FALSE(run.start);
}

TEST_CASE("letting go of one while the other is held opens no menu") {
  Run run;
  run.press(true, true);
  run.wait(0.3);
  run.release(true, false);
  run.wait(0.5);
  CHECK_FALSE(run.select);
  CHECK_FALSE(run.start);
  CHECK(run.reports == 0);
}

TEST_CASE("the report can be asked again after both are let go") {
  Run run;
  run.press(true, true);
  run.wait(ReportChord::HoldSeconds + 0.1);
  run.release(true, true);
  run.wait(0.3);
  run.press(true, true);
  run.wait(ReportChord::HoldSeconds + 0.1);
  CHECK(run.reports == 2);
}

TEST_CASE("a menu press made after a gesture is not lost") {
  Run run;
  run.press(true, true);
  run.wait(0.4);
  run.release(true, true);
  run.wait(0.5);
  run.press(false, true);
  run.release(false, true);
  run.wait(ReportChord::GraceSeconds + 0.05);
  CHECK(run.start);
}

TEST_CASE("disabled (a keyboard, the title) presses pass straight through") {
  Run run;
  run.selectDown = true;
  run.step(true, false, false);
  CHECK(run.select);
  run.startDown = true;
  run.step(false, true, false);
  CHECK(run.start);
  for (int i = 0; i < 90; ++i) {
    run.step(false, false, false);
  }
  CHECK(run.reports == 0);
}

} // namespace dwe::app
