#include <doctest/doctest.h>

#include "pause_box.hpp"

using dwe::app::PauseBox;

TEST_CASE("pause box: Start pauses and the next Start goes on, as handlePause") {
  PauseBox pause;
  CHECK_FALSE(pause.tick(false, false, true).paused);

  const auto opened = pause.tick(true, false, true);
  CHECK(opened.paused);
  CHECK(opened.opened);
  // Held or not pressed again, the game stays paused.
  const auto waiting = pause.tick(false, false, true);
  CHECK(waiting.paused);
  CHECK_FALSE(waiting.opened);

  const auto closed = pause.tick(true, false, true);
  CHECK_FALSE(closed.paused);
  CHECK(closed.closed);
  CHECK_FALSE(pause.paused());
}

TEST_CASE("pause box: no pause where the original's Start does something else") {
  PauseBox pause;
  // The title, a movie, a naming box: Start is not a pause there.
  const auto step = pause.tick(true, false, false);
  CHECK_FALSE(step.paused);
  CHECK_FALSE(step.opened);
  CHECK_FALSE(pause.paused());
}

TEST_CASE("pause box: losing the focus opens the pause once and never ends it") {
  PauseBox pause;
  CHECK_FALSE(pause.focusLost(false).paused);
  const auto opened = pause.focusLost(true);
  CHECK(opened.paused);
  CHECK(opened.opened);
  const auto again = pause.focusLost(true);
  CHECK(again.paused);
  CHECK_FALSE(again.opened);
  CHECK(pause.tick(true, false, true).closed);
}

TEST_CASE("pause box: the options' key ends a pause, also where they are shut, and opens none") {
  PauseBox pause;
  CHECK_FALSE(pause.tick(false, true, true).paused);
  REQUIRE(pause.focusLost(true).opened);
  const auto closed = pause.tick(false, true, true);
  CHECK(closed.closed);
  CHECK_FALSE(closed.paused);
  // A fade under the pause does not lock it.
  REQUIRE(pause.focusLost(true).opened);
  CHECK(pause.tick(false, true, false).closed);
}
