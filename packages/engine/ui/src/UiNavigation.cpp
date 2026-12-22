#include <UiNavigation.hpp>

#include <cstddef>

namespace dwe::ui {
namespace {

constexpr std::array Directions{NavCommand::Up, NavCommand::Down, NavCommand::Left,
                                NavCommand::Right};
constexpr std::array Presses{NavCommand::Confirm,
                             NavCommand::Cancel,
                             NavCommand::Menu,
                             NavCommand::TabPrevious,
                             NavCommand::TabNext,
                             NavCommand::BattleStanceAggressive,
                             NavCommand::BattleStanceHold,
                             NavCommand::BattleStanceDistance,
                             NavCommand::BattleStanceDefend,
                             NavCommand::BattleSlot1,
                             NavCommand::BattleSlot2,
                             NavCommand::BattleSlot3,
                             NavCommand::BattleTarget,
                             NavCommand::CardCharge,
                             NavCommand::CardRedraw,
                             NavCommand::CardLook,
                             NavCommand::CardMenu};

} // namespace

std::string_view actionOf(NavCommand command) {
  switch (command) {
  case NavCommand::Up:
    return "nav_up";
  case NavCommand::Down:
    return "nav_down";
  case NavCommand::Left:
    return "nav_left";
  case NavCommand::Right:
    return "nav_right";
  case NavCommand::Confirm:
    return "confirm";
  case NavCommand::Cancel:
    return "cancel";
  case NavCommand::Menu:
    return "menu";
  case NavCommand::TabPrevious:
    return "tab_previous";
  case NavCommand::TabNext:
    return "tab_next";
  case NavCommand::BattleStanceAggressive:
    return "battle_stance_aggressive";
  case NavCommand::BattleStanceHold:
    return "battle_stance_hold";
  case NavCommand::BattleStanceDistance:
    return "battle_stance_distance";
  case NavCommand::BattleStanceDefend:
    return "battle_stance_defend";
  case NavCommand::BattleSlot1:
    return "battle_slot_1";
  case NavCommand::BattleSlot2:
    return "battle_slot_2";
  case NavCommand::BattleSlot3:
    return "battle_slot_3";
  case NavCommand::BattleTarget:
    return "battle_target";
  case NavCommand::CardCharge:
    return "card_charge";
  case NavCommand::CardRedraw:
    return "card_redraw";
  case NavCommand::CardLook:
    return "card_look";
  case NavCommand::CardMenu:
    return "card_menu";
  }
  return "";
}

void Navigation::tick(const ActionInput& input, double seconds, std::vector<NavCommand>& steps) {
  if (waitForRelease_) {
    bool anyDown = false;
    for (const NavCommand direction : Directions) {
      anyDown = anyDown || input.isDown(actionOf(direction));
    }
    waitForRelease_ = anyDown;
  }
  for (std::size_t index = 0; index < Directions.size(); ++index) {
    const std::string_view action = actionOf(Directions.at(index));
    HeldDirection& held = directions_.at(index);
    // A tap shorter than a tick is down and up again before the tick runs; wasPressed still reports
    // it.
    const bool pressed = input.wasPressed(action) && !waitForRelease_;
    const bool down = input.isDown(action) && !waitForRelease_;
    if (pressed || (down && !held.down)) {
      steps.push_back(Directions.at(index));
      held.untilRepeat = timing_.firstRepeatSeconds;
    } else if (down) {
      held.untilRepeat -= seconds;
      if (held.untilRepeat <= 0.0) {
        steps.push_back(Directions.at(index));
        held.untilRepeat += timing_.repeatSeconds;
      }
    }
    held.down = down;
  }
  for (const NavCommand press : Presses) {
    if (input.wasPressed(actionOf(press))) {
      steps.push_back(press);
    }
  }
}

void Navigation::reset() {
  directions_ = {};
  waitForRelease_ = true;
}

} // namespace dwe::ui
