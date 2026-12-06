#include <doctest/doctest.h>

#include "touch/touch_action_rules.hpp"

namespace dwe::app::touch {

using input::touch::TouchAction;
using Interaction = game::field::TalkReach::Interaction;

TEST_CASE("without a game the big touch button confirms") {
  CHECK(touchActionFor({}) == TouchAction::Accept);
}

TEST_CASE("in the field the big touch button follows what is in reach") {
  const TouchActionScene field{.playing = true};
  CHECK(touchActionFor(field) == TouchAction::Praise);
  TouchActionScene talk = field;
  talk.interaction = Interaction::Talk;
  CHECK(touchActionFor(talk) == TouchAction::Talk);
  TouchActionScene cell = field;
  cell.interaction = Interaction::Cell;
  CHECK(touchActionFor(cell) == TouchAction::Accept);
  TouchActionScene fishing = talk;
  fishing.fishing = true;
  CHECK(touchActionFor(fishing) == TouchAction::Fish);
}

TEST_CASE("a menu, a battle or a training takes the big touch button") {
  const TouchActionScene fishing{.playing = true, .fishing = true};
  TouchActionScene menu = fishing;
  menu.menuOpen = true;
  CHECK(touchActionFor(menu) == TouchAction::Accept);
  TouchActionScene battle = fishing;
  battle.battle = true;
  CHECK(touchActionFor(battle) == TouchAction::Accept);
  TouchActionScene training = fishing;
  training.training = true;
  CHECK(touchActionFor(training) == TouchAction::Accept);
}

} // namespace dwe::app::touch
