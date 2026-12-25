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
                             NavCommand::CardMenu,
                             NavCommand::MapZoomIn,
                             NavCommand::MapZoomOut,
                             NavCommand::MapHome,
                             NavCommand::MapGoal,
                             NavCommand::MapFilters,
                             NavCommand::MapSearch,
                             NavCommand::MapLegend,
                             NavCommand::MapFriend,
                             NavCommand::MapBack,
                             NavCommand::BattleSlot4,
                             NavCommand::DeckRemove,
                             NavCommand::DeckSide,
                             NavCommand::DeckFilters,
                             NavCommand::DeckComplete,
                             NavCommand::DeckRename,
                             NavCommand::DeckMenu,
                             NavCommand::DeckPagePrevious,
                             NavCommand::DeckPageNext};

// The action of each step, in the order of NavCommand.
constexpr std::array<std::string_view, 39> Actions{
    "nav_up",
    "nav_down",
    "nav_left",
    "nav_right",
    "confirm",
    "cancel",
    "menu",
    "tab_previous",
    "tab_next",
    "battle_stance_aggressive",
    "battle_stance_hold",
    "battle_stance_distance",
    "battle_stance_defend",
    "battle_slot_1",
    "battle_slot_2",
    "battle_slot_3",
    "battle_target",
    "card_charge",
    "card_redraw",
    "card_look",
    "card_menu",
    "map_zoom_in",
    "map_zoom_out",
    "map_home",
    "map_goal",
    "map_filters",
    "map_search",
    "map_legend",
    "map_friend",
    "map_back",
    "battle_slot_4",
    "deck_remove",
    "deck_side",
    "deck_filters",
    "deck_complete",
    "deck_rename",
    "deck_menu",
    "deck_page_previous",
    "deck_page_next",
};
static_assert(static_cast<std::size_t>(NavCommand::DeckPageNext) + 1 == Actions.size());

} // namespace

std::string_view actionOf(NavCommand command) {
  return Actions.at(static_cast<std::size_t>(command));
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
