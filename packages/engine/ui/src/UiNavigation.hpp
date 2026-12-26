#pragma once

#include <UiHostInput.hpp>

#include <array>
#include <cstdint>
#include <string_view>
#include <vector>

namespace dwe::ui {

// One step of menu navigation. Every device produces the same steps, so a menu works the same with
// each. TabPrevious and TabNext switch the tabs of a page that has them (the options' Q and E, the
// pad's shoulders); a page without tabs ignores them. The battle's quick steps (the Folder stance
// commands, the techniques' slots and the next foe) reach only the battle screen's own handler, and
// the card duel's (charge, new hand, look at a card, its menu) only its table's, and the world
// map's and the deck builder's tools only their own: the other documents ignore them
// (apps/docs/architecture/controls.md).
enum class NavCommand : std::uint8_t {
  Up,
  Down,
  Left,
  Right,
  Confirm,
  Cancel,
  Menu,
  TabPrevious,
  TabNext,
  BattleStanceAggressive,
  BattleStanceHold,
  BattleStanceDistance,
  BattleStanceDefend,
  BattleSlot1,
  BattleSlot2,
  BattleSlot3,
  BattleTarget,
  CardCharge,
  CardRedraw,
  CardLook,
  CardMenu,
  MapZoomIn,
  MapZoomOut,
  MapHome,
  MapGoal,
  MapFilters,
  MapSearch,
  MapLegend,
  MapFriend,
  MapBack,
  BattleSlot4,
  DeckRemove,
  DeckSide,
  DeckFilters,
  DeckComplete,
  DeckRename,
  DeckMenu,
  DeckPagePrevious,
  DeckPageNext
};

// The action of each step: the menus use the same actions as the game, so rebinding them rebinds
// both.
[[nodiscard]] std::string_view actionOf(NavCommand command);

// How a held direction repeats, as a held key does.
struct NavigationTiming {
  double firstRepeatSeconds = 0.40;
  double repeatSeconds = 0.09;
};

// Turns the input's actions into navigation steps, once per logic tick. A direction steps when it
// goes down and then repeats while it is held; confirm, cancel, menu and the tab steps step once
// per press. Sticks count as held past the input's threshold, so the stick, the D-pad and the keys
// all navigate.
class Navigation {
public:
  explicit Navigation(NavigationTiming timing = {}) : timing_{timing} {}

  // Appends the steps of one tick of the given length.
  void tick(const ActionInput& input, double seconds, std::vector<NavCommand>& steps);

  // Forgets the held directions, so a direction already held when a menu opens does not repeat into
  // it.
  void reset();

private:
  struct HeldDirection {
    bool down = false;
    double untilRepeat = 0.0;
  };

  NavigationTiming timing_;
  std::array<HeldDirection, 4> directions_{};
  bool waitForRelease_ = false;
};

} // namespace dwe::ui
