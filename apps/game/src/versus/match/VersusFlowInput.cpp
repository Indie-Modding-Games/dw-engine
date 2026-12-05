#include <NetSignal.hpp>

#include <algorithm>
#include <charconv>
#include <cstddef>
#include <cstdint>
#include <string_view>
#include <vector>

#include "versus/match/VersusFlowState.hpp"

namespace dwe::app::versus_flow {
namespace {

using game::battle::Command;

// A second cancel within 2 seconds leaves the series.
constexpr std::int32_t LeaveFrames = 40;
// The menu's entries: host, join, back.
constexpr std::int32_t MenuEntries = 3;
// The host's setup rows: the series' length and its arena.
constexpr std::int32_t SetupRows = 2;
// vs_combat.c: VS__tickInput: a move along the command strip plays playSound(0, 2) and a pick
// playSound(0, 3).
constexpr std::int32_t MoveSound = 2;
constexpr std::int32_t PickSound = 3;

// The keyboard's characters a room code has; the code itself is checked on Enter.
bool entryCharacter(char letter) {
  return (letter >= '0' && letter <= '9') || (letter >= 'a' && letter <= 'z') ||
         (letter >= 'A' && letter <= 'Z');
}

// A document action as the menus read it: a confirm, a cancel, or a step along the rows.
struct Press {
  bool confirm = false;
  bool cancel = false;
  std::int32_t step = 0;
};

Press pressOf(std::string_view action) {
  return {.confirm = action == "confirm",
          .cancel = action == "cancel" || action == "menu",
          .step = (action == "up" || action == "left")      ? -1
                  : (action == "down" || action == "right") ? 1
                                                            : 0};
}

void actInMenu(VersusFlowState& s, const Press& press) {
  if (press.cancel) {
    s.closed = true;
    return;
  }
  if (!press.confirm) {
    moveCursor(s, press.step, MenuEntries);
    return;
  }
  if (s.menu.cursor == 0) {
    s.view = View::HostSetup;
  } else if (s.menu.cursor == 1) {
    s.view = View::JoinEntry;
    s.menu.typed.clear();
    s.menu.badEntry = false;
  } else {
    s.closed = true;
  }
  s.menu.cursor = 0;
}

void actInSetup(VersusFlowState& s, const Press& press, bool across) {
  const auto* rules = s.desc.battles != nullptr ? &s.desc.battles->tables().rules() : nullptr;
  const auto choices = rules != nullptr && rules->versus
                           ? static_cast<std::int32_t>(rules->versus->series.size())
                           : 1;
  const auto arenas = rules != nullptr && rules->versus
                          ? static_cast<std::int32_t>(rules->versus->arenas.size())
                          : 1;
  if (press.cancel) {
    reset(s);
  } else if (press.confirm) {
    startHosting(s);
  } else if (!across) {
    moveCursor(s, press.step, SetupRows);
  } else if (s.menu.cursor == 0) {
    s.menu.seriesChoice = std::clamp(s.menu.seriesChoice + press.step, 0, std::max(choices - 1, 0));
  } else {
    // vs_select.c: VS__tickSelectMap: left and right go round the stages.
    s.menu.arenaChoice =
        (s.menu.arenaChoice + press.step + std::max(arenas, 1)) % std::max(arenas, 1);
  }
}

void actInEntry(VersusFlowState& s, const Press& press) {
  if (press.confirm) {
    startJoining(s);
  } else if (press.cancel && s.menu.typed.empty()) {
    reset(s);
  } else if (press.cancel) {
    s.menu.typed.pop_back();
    s.menu.badEntry = false;
  }
}

void actInSavePick(VersusFlowState& s, const Press& press) {
  VersusMenu& menu = s.menu;
  if (press.cancel) {
    leave(s);
  } else if (!press.confirm) {
    moveCursor(s, press.step, static_cast<std::int32_t>(menu.saves.size()));
  } else if (menu.cursor >= 0 && static_cast<std::size_t>(menu.cursor) < menu.saves.size() &&
             enoughPartners(s, menu.saves.at(static_cast<std::size_t>(menu.cursor)))) {
    menu.save = menu.cursor;
    menu.picks.clear();
    s.view = View::Lineup;
    menu.cursor = 0;
  }
}

void actInLineup(VersusFlowState& s, const Press& press) {
  VersusMenu& menu = s.menu;
  if (press.confirm) {
    pickPartner(s);
  } else if (!press.cancel) {
    moveCursor(s, press.step,
               static_cast<std::int32_t>(
                   menu.saves.at(static_cast<std::size_t>(menu.save)).partners.size()));
  } else if (menu.picks.empty()) {
    s.view = View::SavePick;
    menu.cursor = menu.save;
  } else {
    menu.picks.pop_back();
  }
}

void actInMatch(VersusFlowState& s, std::string_view action) {
  if (action == "cancel" || action == "menu") {
    if (s.leaveFrames > 0) {
      leave(s);
    } else {
      s.leaveFrames = LeaveFrames;
    }
    return;
  }
  VersusBattleView* view = s.desc.view;
  if (view != nullptr && view->presenting()) {
    // The entrance and the banner take the confirm (vs_intro.c: VS__runIntro cuts a fighter's
    // run short); no command goes before the fight.
    s.confirmed = s.confirmed || action == "confirm";
    return;
  }
  const std::vector<Command> menu = localMenu(s);
  const auto count = static_cast<std::int32_t>(menu.size());
  // vs_combat.c: VS__tickInput: the strip runs right to left from the second command (the first is
  // the finisher, which has its own button): left goes to the next one, right to the one before,
  // and each end goes round to the other.
  if (count > 1 && (action == "left" || action == "right")) {
    const std::int32_t step = action == "left" ? 1 : -1;
    s.menu.cursor = s.menu.cursor + step > count - 1
                        ? 1
                        : (s.menu.cursor + step < 1 ? count - 1 : s.menu.cursor + step);
    if (view != nullptr) {
      view->menuSound(MoveSound);
    }
  } else if (action == "confirm" && s.menu.cursor >= 1 && s.menu.cursor < count) {
    s.series->command(menu.at(static_cast<std::size_t>(s.menu.cursor)));
    if (view != nullptr) {
      view->menuSound(PickSound);
    }
  } else if (action == "finisher" && s.series->battle() != nullptr) {
    // The square button calls the finisher once its gauge is full (VS__tickInput).
    const game::battle::Fighter& own =
        s.series->battle()->state().fighters.at(s.series->localFighter());
    if (own.finisherGoal > 0 && own.finisherProgress >= own.finisherGoal) {
      s.series->command(Command::Finisher);
      if (view != nullptr) {
        view->menuSound(PickSound);
      }
    }
  }
}

} // namespace

void act(VersusFlowState& s, std::string_view action) {
  if (action.starts_with("pick:")) {
    std::int32_t row = 0;
    const std::string_view number = action.substr(5);
    std::from_chars(number.data(), number.data() + number.size(), row);
    s.menu.cursor = row;
    act(s, "confirm");
    return;
  }
  const Press press = pressOf(action);
  switch (s.view) {
  case View::Menu:
    actInMenu(s, press);
    return;
  case View::HostSetup:
    actInSetup(s, press, action == "left" || action == "right");
    return;
  case View::JoinEntry:
    actInEntry(s, press);
    return;
  case View::Hosting:
  case View::Joining:
  case View::WaitingLineup:
    if (press.cancel) {
      leave(s);
    }
    return;
  case View::SavePick:
    actInSavePick(s, press);
    return;
  case View::Lineup:
    actInLineup(s, press);
    return;
  case View::Match:
    actInMatch(s, action);
    return;
  case View::Intermission:
    // The score screen reads no button (VS_tickVersusIntro); without it a confirm cuts the wait.
    if (press.confirm && !s.score) {
      s.intermissionFrames = 0;
    } else if (press.cancel) {
      leave(s);
    }
    return;
  case View::Result:
  case View::Error:
    if (press.confirm || press.cancel) {
      leave(s);
    }
    return;
  }
}

void type(VersusFlowState& s, std::string_view text, bool enter) {
  if (s.view != View::JoinEntry) {
    return;
  }
  for (const char letter : text) {
    if (entryCharacter(letter) && s.menu.typed.size() < net::RoomCodeLength) {
      s.menu.typed.push_back(letter);
      s.menu.badEntry = false;
    }
  }
  if (enter) {
    startJoining(s);
  }
}

} // namespace dwe::app::versus_flow
