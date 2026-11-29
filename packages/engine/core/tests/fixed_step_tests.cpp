#include <dwe/core/fixed_step.hpp>

#include <doctest/doctest.h>

using dwe::core::FixedStep;

TEST_CASE("a frame shorter than a tick runs no tick and accumulates") {
  FixedStep step{0.01, 0.25};
  CHECK(step.advance(0.004) == 0);
  CHECK(step.alpha() == doctest::Approx(0.4));
}

TEST_CASE("accumulated time becomes ticks") {
  FixedStep step{0.01, 0.25};
  CHECK(step.advance(0.006) == 0);
  CHECK(step.advance(0.006) == 1);
  CHECK(step.alpha() == doctest::Approx(0.2));
}

TEST_CASE("a long frame is capped") {
  FixedStep step{0.01, 0.25};
  CHECK(step.advance(10.0) == 25);
}

TEST_CASE("negative time is ignored") {
  FixedStep step{0.01, 0.25};
  CHECK(step.advance(-1.0) == 0);
  CHECK(step.alpha() == doctest::Approx(0.0));
}

TEST_CASE("frames of exactly one tick run one tick each, without drifting") {
  FixedStep step{1.0 / 60.0, 0.25};
  int ticks = 0;
  for (int frame = 0; frame < 60 * 60; ++frame) {
    ticks += step.advance(1.0 / 60.0);
  }
  CHECK(ticks == 60 * 60);
}

TEST_CASE("after a reset the next frame runs only its own ticks") {
  FixedStep step{0.01, 0.25};
  CHECK(step.advance(0.005) == 0);
  step.reset();
  CHECK(step.alpha() == doctest::Approx(0.0));
  CHECK(step.advance(0.01) == 1);
}

TEST_CASE("the time taken in is the frame's, capped as the ticks are") {
  FixedStep step{0.01, 0.25};
  CHECK(step.takenSeconds() == doctest::Approx(0.0));
  CHECK(step.advance(0.004) == 0);
  CHECK(step.takenSeconds() == doctest::Approx(0.004));
  CHECK(step.advance(10.0) == 25);
  CHECK(step.takenSeconds() == doctest::Approx(0.25));
  CHECK(step.advance(-1.0) == 0);
  CHECK(step.takenSeconds() == doctest::Approx(0.0));
  CHECK(step.advance(0.02) == 2);
  step.reset();
  CHECK(step.takenSeconds() == doctest::Approx(0.0));
}

TEST_CASE("a frame runs at most maxTicks ticks and drops the rest") {
  FixedStep step{0.01, 0.25, 4};
  CHECK(step.advance(0.105) == 4);
  CHECK(step.droppedTicks() == 6);
  CHECK(step.alpha() == doctest::Approx(0.5));
  CHECK(step.takenSeconds() == doctest::Approx(0.045));
  CHECK(step.advance(0.01) == 1);
  CHECK(step.droppedTicks() == 0);
  CHECK(step.takenSeconds() == doctest::Approx(0.01));
}

TEST_CASE("ticks that cost more than their time do not feed longer frames") {
  // Each tick takes twice its own time: without a cap every frame would run more ticks than the
  // last, up to the long frame's cap.
  constexpr double Tick = 1.0 / 60.0;
  constexpr int MaxTicks = 4;
  FixedStep step{Tick, 0.25, MaxTicks};
  double frame = Tick;
  for (int n = 0; n < 600; ++n) {
    const int ticks = step.advance(frame);
    CHECK(ticks <= MaxTicks);
    frame = Tick + (ticks * 2.0 * Tick);
  }
  CHECK(frame <= Tick * (1 + (2 * MaxTicks)) + 1e-9);
}
