#include <FieldClock.hpp>

#include <doctest/doctest.h>

#include "shared_pause.hpp"

using dwe::app::fieldPromptsShown;
using dwe::app::localMenusOpen;
using dwe::app::LocalScreens;
using dwe::app::localScreensBusy;
using dwe::app::localScreensHoldWorld;
using dwe::features::field::FieldClock;
using dwe::features::field::fieldClockOf;

TEST_CASE("alone, the menus and Start's pause stop the game as in the original") {
  CHECK(localScreensHoldWorld({.gameMenu = true}, false));
  CHECK(localScreensHoldWorld({.mainMenu = true}, false));
  CHECK(localScreensHoldWorld({.partnerMenu = true}, false));
  CHECK(localScreensHoldWorld({.pauseBox = true}, false));
  CHECK_FALSE(localScreensHoldWorld({}, false));
}

TEST_CASE("in a shared world one player's menus and pause stop nothing of it (#415)") {
  const LocalScreens all{.gameMenu = true, .mainMenu = true, .partnerMenu = true, .pauseBox = true};
  CHECK_FALSE(localScreensHoldWorld(all, true));
  // The field behind them runs, so the world's clock and a battle another player starts go on.
  CHECK(fieldClockOf({.gameMenu = localScreensHoldWorld({.gameMenu = true}, true),
                      .otherScreen = localScreensHoldWorld({.pauseBox = true}, true)}) ==
        FieldClock::Running);
  CHECK(fieldClockOf({.gameMenu = localScreensHoldWorld({.gameMenu = true}, false)}) ==
        FieldClock::MenuRest);
}

TEST_CASE("a player with a menu, a partner page or a dialog open offers no partner to a battle") {
  CHECK(localScreensBusy({.gameMenu = true}));
  CHECK(localScreensBusy({.partnerMenu = true}));
  CHECK(localScreensBusy({.question = true}));
  CHECK(localScreensBusy({.dialog = true}));
  CHECK_FALSE(localScreensBusy({.pauseBox = true}));
  CHECK_FALSE(localScreensBusy({}));
}

TEST_CASE("a menu, a partner page or a question hides the other players' tags; a talk does not") {
  CHECK(localMenusOpen({.gameMenu = true}));
  CHECK(localMenusOpen({.mainMenu = true}));
  CHECK(localMenusOpen({.partnerMenu = true}));
  CHECK(localMenusOpen({.question = true}));
  CHECK_FALSE(localMenusOpen({.dialog = true}));
  CHECK_FALSE(localMenusOpen({.pauseBox = true}));
}

TEST_CASE("the field's prompts hide under any menu, page, dialog or pause, and while it stops") {
  CHECK(fieldPromptsShown({}, true));
  CHECK_FALSE(fieldPromptsShown({}, false));
  CHECK_FALSE(fieldPromptsShown({.gameMenu = true}, true));
  CHECK_FALSE(fieldPromptsShown({.mainMenu = true}, true));
  CHECK_FALSE(fieldPromptsShown({.partnerMenu = true}, true));
  CHECK_FALSE(fieldPromptsShown({.pauseBox = true}, true));
  CHECK_FALSE(fieldPromptsShown({.dialog = true}, true));
}
