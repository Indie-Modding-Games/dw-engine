#include <doctest/doctest.h>

#include "evolution_notice.hpp"

namespace dwe::app {
namespace {

TEST_CASE("hold to cancel: a press held for forty frames fills the hold") {
  CancelHold hold;
  hold.step(false);
  for (int frame = 1; frame < CancelHold::Frames; ++frame) {
    CHECK_FALSE(hold.step(true));
  }
  CHECK(hold.step(true));
  CHECK(hold.fill() == doctest::Approx(1.0F));
}

TEST_CASE("hold to cancel: a press from before the prompt does not count until it is let go") {
  CancelHold hold;
  for (int frame = 0; frame < CancelHold::Frames * 2; ++frame) {
    CHECK_FALSE(hold.step(true));
  }
  CHECK(hold.fill() == doctest::Approx(0.0F));
  hold.step(false);
  hold.step(true);
  CHECK(hold.fill() > 0.0F);
}

TEST_CASE("hold to cancel: letting go drains the hold twice as fast") {
  CancelHold hold;
  hold.step(false);
  for (int frame = 0; frame < 20; ++frame) {
    hold.step(true);
  }
  CHECK(hold.fill() == doctest::Approx(0.5F));
  for (int frame = 0; frame < 6; ++frame) {
    CHECK_FALSE(hold.step(false));
  }
  CHECK(hold.fill() == doctest::Approx(0.2F));
  for (int frame = 0; frame < 5; ++frame) {
    hold.step(false);
  }
  CHECK(hold.fill() == doctest::Approx(0.0F));
  for (int frame = 1; frame < CancelHold::Frames; ++frame) {
    CHECK_FALSE(hold.step(true));
  }
  hold.reset();
  CHECK(hold.fill() == doctest::Approx(0.0F));
  CHECK_FALSE(hold.step(true));
}

TEST_CASE("evolution timer info: the short-life warning starts once a game day on the field") {
  LifeWarning warning;
  CHECK_FALSE(warning.update(true, true, 3, false, 0.1));
  CHECK_FALSE(warning.shown());
  CHECK(warning.update(true, true, 3, true, 0.1));
  CHECK(warning.shown());
  CHECK_FALSE(warning.update(true, true, 3, true, LifeWarning::ShowSeconds - 0.5));
  CHECK(warning.shown());
  CHECK_FALSE(warning.update(true, true, 3, false, 10.0));
  CHECK(warning.shown());
  CHECK_FALSE(warning.update(true, true, 3, true, 1.0));
  CHECK_FALSE(warning.shown());
  CHECK_FALSE(warning.update(true, true, 3, true, 1.0));
  CHECK(warning.update(true, true, 4, true, 1.0));
}

TEST_CASE("evolution timer info: a long life or the option off shows no warning") {
  LifeWarning warning;
  CHECK_FALSE(warning.update(true, false, 1, true, 0.1));
  CHECK_FALSE(warning.shown());
  CHECK_FALSE(warning.update(false, true, 1, true, 0.1));
  CHECK_FALSE(warning.shown());
  CHECK(warning.update(true, true, 1, true, 0.1));
  CHECK_FALSE(warning.update(false, true, 1, true, 0.1));
  CHECK_FALSE(warning.shown());
  warning.reset();
  CHECK(warning.update(true, true, 1, true, 0.1));
}

} // namespace
} // namespace dwe::app
