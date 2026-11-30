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

TEST_CASE("cheap ticks all run, however slow the frames") {
  FixedStep step{0.01, 0.25};
  for (int n = 0; n < 10; ++n) {
    step.logicTook(0.0005, 1);
  }
  CHECK(step.advance(0.2) == 20);
  CHECK(step.droppedTicks() == 0);
  CHECK_FALSE(step.spiralling());
}

TEST_CASE("ticks that cost more than their time run only what fits in half the frame") {
  FixedStep step{0.01, 0.25};
  step.logicTook(0.04, 2);
  REQUIRE(step.spiralling());
  CHECK(step.advance(0.105) == 2);
  CHECK(step.droppedTicks() == 8);
  CHECK(step.alpha() == doctest::Approx(0.5));
  CHECK(step.takenSeconds() == doctest::Approx(0.025));
  CHECK(step.advance(0.001) == 0);
  CHECK(step.advance(0.01) == 1);
}

TEST_CASE("one slow tick drops nothing: the cost is smoothed") {
  FixedStep step{0.01, 0.25};
  for (int n = 0; n < 10; ++n) {
    step.logicTook(0.001, 1);
  }
  step.logicTook(0.03, 1);
  CHECK_FALSE(step.spiralling());
}

TEST_CASE("dropping stops only once the cost is well under a tick") {
  FixedStep step{0.01, 0.25};
  step.logicTook(0.012, 1);
  REQUIRE(step.spiralling());
  for (int n = 0; n < 20; ++n) {
    step.logicTook(0.009, 1);
  }
  CHECK(step.spiralling());
  for (int n = 0; n < 20; ++n) {
    step.logicTook(0.005, 1);
  }
  CHECK_FALSE(step.spiralling());
}

TEST_CASE("a bad measurement is ignored") {
  FixedStep step{0.01, 0.25};
  step.logicTook(-1.0, 1);
  step.logicTook(1.0, 0);
  CHECK_FALSE(step.spiralling());
}
