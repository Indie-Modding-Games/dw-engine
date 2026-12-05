#pragma once

#include <Field.hpp>

namespace dwe::app::touch {

// What the big touch button's action depends on (touch_action_rules.hpp).
struct TouchActionScene {
  bool menuOpen = false;
  bool playing = false;
  bool training = false;
  bool battle = false;
  bool fishing = false;
  game::field::TalkReach::Interaction interaction = game::field::TalkReach::Interaction::None;
};

} // namespace dwe::app::touch
