#include "touch_action_rules.hpp"

#include <array>

namespace dwe::app::touch {

namespace {

using input::touch::TouchAction;
using Interaction = game::field::TalkReach::Interaction;

struct TouchActionRule {
  bool (*applies)(const TouchActionScene& scene);
  TouchAction action;
};

// The first rule that applies wins.
constexpr std::array Rules{
    TouchActionRule{.applies =
                        [](const TouchActionScene& scene) {
                          return scene.playing && (scene.training || scene.battle);
                        },
                    .action = TouchAction::Accept},
    TouchActionRule{.applies = [](const TouchActionScene& scene) { return scene.menuOpen; },
                    .action = TouchAction::Accept},
    TouchActionRule{.applies = [](const TouchActionScene& scene) { return !scene.playing; },
                    .action = TouchAction::Accept},
    TouchActionRule{.applies = [](const TouchActionScene& scene) { return scene.fishing; },
                    .action = TouchAction::Fish},
    TouchActionRule{
        .applies =
            [](const TouchActionScene& scene) { return scene.interaction == Interaction::Talk; },
        .action = TouchAction::Talk},
    TouchActionRule{
        .applies =
            [](const TouchActionScene& scene) { return scene.interaction == Interaction::Cell; },
        .action = TouchAction::Accept},
};

constexpr TouchAction FieldAction = TouchAction::Praise;

} // namespace

TouchAction touchActionFor(const TouchActionScene& scene) {
  for (const TouchActionRule& rule : Rules) {
    if (rule.applies(scene)) {
      return rule.action;
    }
  }
  return FieldAction;
}

} // namespace dwe::app::touch
