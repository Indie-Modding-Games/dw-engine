#include <doctest/doctest.h>

#include <algorithm>
#include <array>
#include <cstddef>
#include <string>
#include <string_view>
#include <tuple>
#include <utility>
#include <variant>
#include <vector>

#include "game_pack_fixture.hpp"

namespace dwe::ui {
namespace {

constexpr std::string_view Battle = "battle";
constexpr double FinisherCommand = 12.0;
constexpr double FleeCommand = 1.0;
constexpr double YourCallCommand = 3.0;

void setEntry(Ui& ui, int index, double command, std::string_view label, std::string_view icon,
              bool current) {
  const std::string prefix = "battle.menu." + std::to_string(index) + ".";
  ui.setSetting(prefix + "command", command);
  ui.setSetting(prefix + "label", std::string{label});
  ui.setSetting(prefix + "icon", std::string{icon});
  ui.setSetting(prefix + "available", command != FinisherCommand);
  ui.setSetting(prefix + "current", current);
  ui.setSetting(prefix + "mp_cost", 0.0);
}

bool gaveFlee(Ui& ui) {
  for (const UiCommand& command : ui.takeCommands()) {
    const auto* number = std::get_if<double>(&command.value);
    if (command.name == "battle_command" && number != nullptr && *number == FleeCommand) {
      return true;
    }
  }
  return false;
}

} // namespace

TEST_CASE("the keys reach the flee command of a wild battle's strip in every skin") {
  for (const std::string_view skin : {"original", "modern", "pixel", "devvago"}) {
    CAPTURE(skin);
    fixture::Screen screen{Battle, "es"};
    screen.skin(skin);
    Ui& ui = *screen.ui;
    ui.setSetting("battle.phase", std::string{"fight"});
    ui.setSetting("battle.menu.count", 3.0);
    setEntry(ui, 0, FinisherCommand, "battle.command.finisher", "", false);
    setEntry(ui, 1, FleeCommand, "battle.command.flee", "command-1", false);
    setEntry(ui, 2, YourCallCommand, "battle.command.your_call", "command-3", true);
    ui.show(Battle, true);
    screen.frames();
    std::ignore = ui.takeCommands();
    REQUIRE(ui.focusedElementId(Battle) == "command-2");

    const auto flee = ui.elementRect(Battle, "command-1");
    const auto yourCall = ui.elementRect(Battle, "command-2");
    REQUIRE(flee.has_value());
    REQUIRE(yourCall.has_value());
    const bool fleeOnTheRight = flee->left + flee->right > yourCall->left + yourCall->right;
    screen.press(fleeOnTheRight ? input::keys::Right : input::keys::Left);
    screen.frames();
    CHECK(ui.focusedElementId(Battle) == "command-1");
    screen.press(input::keys::Return);
    screen.frames();
    CHECK(gaveFlee(ui));

    screen.press(fleeOnTheRight ? input::keys::Left : input::keys::Right);
    screen.frames();
    CHECK(ui.focusedElementId(Battle) == "command-2");
  }
}

TEST_CASE("a Folder battle's opening takes a stance in every skin, a Classic one takes nothing") {
  using Entry = std::pair<double, std::string_view>;
  constexpr std::array<Entry, 6> Entries{{
      {8.0, "battle.command.technique_1"},
      {2.0, "battle.command.attack"},
      {4.0, "battle.command.moderate"},
      {5.0, "battle.command.distance"},
      {6.0, "battle.command.defend"},
      {FleeCommand, "battle.command.flee"},
  }};
  constexpr double AttackCommand = 2.0;
  for (const std::string_view skin : {"original", "modern", "pixel", "devvago"}) {
    for (const bool folder : {true, false}) {
      CAPTURE(skin);
      CAPTURE(folder);
      fixture::Screen screen{Battle, "es"};
      screen.skin(skin);
      Ui& ui = *screen.ui;
      ui.setSetting("battle.phase", std::string{"intro"});
      ui.setSetting("battle.intro.step", std::string{"banner"});
      ui.setSetting("battle.folder.active", folder);
      ui.setSetting("battle.menu.count", static_cast<double>(Entries.size()));
      for (std::size_t index = 0; index < Entries.size(); ++index) {
        const auto number = static_cast<int>(Entries[index].first);
        setEntry(ui, static_cast<int>(index), Entries[index].first, Entries[index].second,
                 "command-" + std::to_string(number), index == 1);
      }
      ui.show(Battle, true);
      screen.frames();
      std::ignore = ui.takeCommands();
      REQUIRE(ui.focusedElementId(Battle) == "command-1");

      screen.press(input::keys::Right);
      screen.frames();
      screen.press(input::keys::Return);
      screen.frames();
      std::vector<double> given;
      for (const UiCommand& command : ui.takeCommands()) {
        if (const auto* number = std::get_if<double>(&command.value);
            command.name == "battle_command" && number != nullptr) {
          given.push_back(*number);
        }
      }
      if (folder) {
        // Right goes to the stance drawn right of Aggressive, or back to the leftmost.
        REQUIRE(given.size() == 1);
        CHECK(given.front() != AttackCommand);
        const auto stance = std::ranges::find(Entries, given.front(), &Entry::first);
        REQUIRE(stance != Entries.end());
        CHECK(ui.focusedElementId(Battle) == "command-" + std::to_string(stance - Entries.begin()));
        CHECK(ui.elementHasClass(Battle, "fight", "picking"));
        // The cards bar's buttons show their own focus: the icon strip's cursor stays hidden.
        CHECK(ui.elementHasClass(Battle, "command-cursor", "hidden"));
      } else {
        CHECK(ui.focusedElementId(Battle) == "command-1");
        CHECK(given.empty());
        CHECK(ui.elementHasClass(Battle, "command-cursor", "hidden"));
      }
    }
  }
}

TEST_CASE(
    "the modern Folder strip lays its blocks out apart however many ticks come before a frame") {
  constexpr std::array<std::pair<double, std::string_view>, 8> Entries{{
      {8.0, "battle.command.technique_1"},
      {9.0, "battle.command.technique_2"},
      {FinisherCommand, "battle.command.finisher"},
      {4.0, "battle.command.moderate"},
      {5.0, "battle.command.distance"},
      {6.0, "battle.command.defend"},
      {7.0, "battle.command.change"},
      {FleeCommand, "battle.command.flee"},
  }};
  // The stances' blocks share their borders.
  constexpr float SharedBorder = 1.5F;
  fixture::Screen screen{Battle, "es"};
  screen.skin("modern");
  Ui& ui = *screen.ui;
  ui.setSetting("battle.phase", std::string{"fight"});
  ui.setSetting("battle.folder.active", true);
  ui.setSetting("battle.menu.count", static_cast<double>(Entries.size()));
  for (std::size_t index = 0; index < Entries.size(); ++index) {
    setEntry(ui, static_cast<int>(index), Entries[index].first, Entries[index].second, "",
             index == 0);
  }
  ui.show(Battle, true);
  // A slow machine runs several logic ticks before the window lays the strip out and draws it.
  for (int tick = 0; tick < 8; ++tick) {
    ui.tick(screen.input, 1.0 / 60.0);
    screen.input.endTick();
  }
  screen.frames(10);
  REQUIRE(ui.elementHasClass(Battle, "command-row", "bar"));
  for (std::size_t first = 0; first < Entries.size(); ++first) {
    for (std::size_t second = first + 1; second < Entries.size(); ++second) {
      CAPTURE(first);
      CAPTURE(second);
      const auto a = ui.elementRect(Battle, "command-" + std::to_string(first));
      const auto b = ui.elementRect(Battle, "command-" + std::to_string(second));
      REQUIRE(a.has_value());
      REQUIRE(b.has_value());
      const bool overlap = a->left + SharedBorder < b->right && b->left + SharedBorder < a->right &&
                           a->top < b->bottom && b->top < a->bottom;
      CHECK_FALSE(overlap);
    }
  }
}

} // namespace dwe::ui
