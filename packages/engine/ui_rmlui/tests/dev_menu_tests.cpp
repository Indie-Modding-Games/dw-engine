// The developer menu (docs/modules/apps/game.md, «Developer tools»): its sections and their pages.
// The quick page moves the date and says what the game did with it, a game with more players says
// why it does not, the lists filter and tell the copies of a name apart, over the title only the
// switches show, and every page stays inside the window with its texts inside their boxes, in every
// skin.

#include <doctest/doctest.h>

#include <algorithm>
#include <array>
#include <cstddef>
#include <format>
#include <string>
#include <string_view>
#include <tuple>
#include <utility>
#include <variant>
#include <vector>

#include "ScreenChecks.hpp"
#include "ShippedLanguages.hpp"
#include "game_pack_fixture.hpp"

namespace dwe::ui {
namespace {

using fixture::Screen;

constexpr std::string_view Menu = "dev_menu";
constexpr std::array<std::string_view, 5> DevMenuSkins{"original", "ribbon", "modern", "pixel",
                                                       "devvago"};
constexpr int Sections = 7;
constexpr int TimeSection = 1;
constexpr int ItemsSection = 2;
constexpr int SpeciesSection = 4;
constexpr int SettingsSection = 6;
constexpr int Settled = 20;

std::vector<std::string> runLines(const std::vector<UiCommand>& commands) {
  std::vector<std::string> lines;
  for (const UiCommand& command : commands) {
    if (command.name == "dev_menu_run") {
      lines.push_back(std::get<std::string>(command.value));
    }
  }
  return lines;
}

// The options that only this menu lists, in its order.
constexpr std::array<std::string_view, 26> Options{"world_map",
                                                   "care_menu",
                                                   "care_bubbles",
                                                   "sprint",
                                                   "battle_bag_filter",
                                                   "menu_vitals",
                                                   "farm_bubble",
                                                   "bulk_trades",
                                                   "long_names",
                                                   "optional_partner_name",
                                                   "hold_to_cancel_evolution",
                                                   "generous_talk",
                                                   "angemon_event_zone",
                                                   "whamon_in_water",
                                                   "model_characters",
                                                   "widescreen_pictures",
                                                   "chibi_style",
                                                   "continuous_music",
                                                   "reverb",
                                                   "save_notice",
                                                   "need_bubble_stack",
                                                   "shop_job_bar",
                                                   "name_spacing",
                                                   "shop_extras",
                                                   "remember_chart_place",
                                                   "animated_icons"};
constexpr std::size_t Rows = 10;
constexpr std::size_t Switches = 2;

void publishDate(Ui& ui, double day) {
  ui.setSetting("dev_menu.day", day);
  ui.setSetting("dev_menu.next_cup", 9.0);
  ui.setSetting("dev_menu.revision", day);
}

void publishGame(Ui& ui) {
  ui.setSetting("dev_menu.game", true);
  ui.setSetting("dev_menu.can_jump", true);
  ui.setSetting("dev_menu.year", 2.0);
  ui.setSetting("dev_menu.days_per_year", 30.0);
  ui.setSetting("dev_menu.hour", 8.0);
  ui.setSetting("dev_menu.minute", 5.0);
  ui.setSetting("dev_menu.clock_speed", 1.0);
  ui.setSetting("dev_menu.money", 999999.0);
  ui.setSetting("dev_menu.partner.level", 3.0);
  ui.setSetting("dev_menu.partner.hp", 9999.0);
  publishDate(ui, 4.0);
}

void publishSpecies(Ui& ui, int count) {
  ui.setSetting("dev_menu.species.count", static_cast<double>(count));
  for (int index = 0; index < count; ++index) {
    const std::string base = std::format("dev_menu.species.{}.", index);
    ui.setSetting(base + "id", std::format("form_{}", index));
    ui.setSetting(base + "name", std::string{});
    ui.setSetting(base + "group", static_cast<double>((index % 5) + 1));
  }
}

void show(Screen& screen) {
  screen.ui->show(Menu, true);
  screen.frames(Settled);
  std::ignore = screen.ui->takeCommands();
}

void goDown(Screen& screen, int steps) {
  for (int step = 0; step < steps; ++step) {
    screen.press(input::keys::Down);
  }
  screen.frames();
}

void clickOn(Screen& screen, std::string_view id) {
  const auto box = screen.ui->elementDrawnRect(Menu, id);
  REQUIRE(box.has_value());
  std::ignore = screen.ui->handleEvent(platform::MouseMoved{.x = (box->left + box->right) / 2.0F,
                                                            .y = (box->top + box->bottom) / 2.0F});
  for (const bool down : {true, false}) {
    std::ignore = screen.ui->handleEvent(
        platform::MouseButtonChanged{.button = platform::MouseButton::Left, .down = down});
  }
  screen.frames();
}

void enterSection(Screen& screen, int section) {
  goDown(screen, section);
  screen.press(input::keys::Return);
  screen.frames();
}

void checkPage(const Screen& screen, int width, int height) {
  const auto stage = screen.ui->elementDrawnRect(Menu, "stage");
  REQUIRE(stage.has_value());
  const Ui::Rect window = fixture::windowOf(width, height);
  CHECK(stage->left >= window.left);
  CHECK(stage->top >= window.top);
  CHECK(stage->right <= window.right);
  CHECK(stage->bottom <= window.bottom);
  fixture::reportOverflows(*screen.ui);
  CHECK(screen.ui->overflowingTexts().empty());
}

} // namespace

TEST_CASE("the developer menu moves the date and says the one the game answers with") {
  for (const std::string_view skin : DevMenuSkins) {
    CAPTURE(skin);
    Screen screen{Menu};
    screen.skin(skin);
    publishGame(*screen.ui);
    show(screen);
    CHECK(screen.ui->elementText(Menu, "now-day-text") == "Day 4, year 2");
    CHECK(screen.ui->elementText(Menu, "quick-cup-text") == "Next cup: day 9");
    screen.press(input::keys::Return);
    CHECK(screen.ui->focusedElementId(Menu) == "quick-day-next");
    screen.press(input::keys::Return);
    CHECK(runLines(screen.ui->takeCommands()) == std::vector<std::string>{R"(date("days 1"))"});
    screen.frames();
    // Nothing is said until the game answers.
    CHECK(screen.ui->elementText(Menu, "done-text").empty());
    publishDate(*screen.ui, 5.0);
    screen.ui->setSetting("dev_menu.answer", 1.0);
    screen.frames();
    CHECK(screen.ui->elementText(Menu, "now-day-text") == "Day 5, year 2");
    CHECK(screen.ui->elementText(Menu, "done-text") == "Done: Day 5, year 2, 8:05");
    CHECK(screen.ui->elementText(Menu, "card-again-value") == "+1 day");
    // An answer that moved nothing says so.
    screen.press(input::keys::Return);
    screen.ui->setSetting("dev_menu.answer", 2.0);
    screen.frames();
    CHECK(screen.ui->elementText(Menu, "done-text") == "Nothing changed");
  }
}

TEST_CASE("the developer menu says why a game with more players keeps its date") {
  Screen screen{Menu};
  publishGame(*screen.ui);
  screen.ui->setSetting("dev_menu.can_jump", false);
  show(screen);
  screen.press(input::keys::Return);
  screen.press(input::keys::Return);
  screen.frames();
  CHECK(runLines(screen.ui->takeCommands()).empty());
  CHECK(screen.ui->elementText(Menu, "done-text")
            .starts_with("In a game with more players the day is everybody's"));
}

TEST_CASE("the developer menu says why an ageing partner's day only goes forward") {
  Screen screen{Menu};
  publishGame(*screen.ui);
  show(screen);
  enterSection(screen, TimeSection);
  CHECK(screen.ui->focusedElementId(Menu) == "day-4");
  clickOn(screen, "time-ages");
  clickOn(screen, "time-day-back");
  CHECK(runLines(screen.ui->takeCommands()).empty());
  CHECK(screen.ui->elementText(Menu, "done-text") ==
        "While the partner ages, the day only goes forward");
  clickOn(screen, "time-day-next");
  CHECK(runLines(screen.ui->takeCommands()) == std::vector<std::string>{R"(date("days 1 ages"))"});
  publishDate(*screen.ui, 5.0);
  screen.ui->setSetting("dev_menu.answer", 1.0);
  screen.frames();
  CHECK(screen.ui->elementText(Menu, "day-about-text").starts_with("Day 5"));
}

TEST_CASE("the developer menu's lists run their entry and show what the filter leaves") {
  Screen screen{Menu};
  publishGame(*screen.ui);
  publishSpecies(*screen.ui, 45);
  show(screen);
  enterSection(screen, SpeciesSection);
  CHECK(screen.ui->focusedElementId(Menu) == "cell-1");
  CHECK(screen.ui->elementText(Menu, "cell-20-name") == "form_19");
  screen.press(input::keys::Return);
  CHECK(runLines(screen.ui->takeCommands()) == std::vector<std::string>{R"(evolve("form_0"))"});
  // Four rows show: the fifth comes when the cursor goes past them.
  goDown(screen, 4);
  CHECK(screen.ui->focusedElementId(Menu) == "cell-16");
  CHECK(screen.ui->elementText(Menu, "cell-16-name") == "form_20");
  // The wheel over the cells turns the list a row, and back.
  const auto cells = screen.ui->elementDrawnRect(Menu, "cells");
  REQUIRE(cells.has_value());
  std::ignore = screen.ui->handleEvent(
      platform::MouseMoved{.x = cells->left + 20.0F, .y = cells->top + 20.0F});
  std::ignore = screen.ui->handleEvent(platform::MouseWheelMoved{.x = 0.0F, .y = -1.0F});
  screen.frames();
  CHECK(screen.ui->elementText(Menu, "cell-1-name") == "form_10");
  std::ignore = screen.ui->handleEvent(platform::MouseWheelMoved{.x = 0.0F, .y = 1.0F});
  screen.frames();
  CHECK(screen.ui->elementText(Menu, "cell-1-name") == "form_5");
  screen.ui->setSetting("dev_menu.filter", std::string{"form_4"});
  screen.frames();
  CHECK(screen.ui->elementText(Menu, "cell-1-name") == "form_4");
  CHECK(screen.ui->elementText(Menu, "cell-2-name") == "form_40");
  CHECK(screen.ui->elementShown(Menu, "cell-6"));
  CHECK_FALSE(screen.ui->elementShown(Menu, "cell-7"));
}

TEST_CASE("the developer menu's search ends with Enter and stays shut") {
  Screen screen{Menu};
  publishGame(*screen.ui);
  screen.ui->setSetting("dev_menu.filtering", false);
  show(screen);
  enterSection(screen, ItemsSection);
  const auto filterWords = [&screen] {
    std::vector<std::string> words;
    for (const UiCommand& command : screen.ui->takeCommands()) {
      if (command.name == "dev_menu_filter") {
        words.push_back(std::get<std::string>(command.value));
      }
    }
    return words;
  };
  clickOn(screen, "search");
  CHECK(filterWords() == std::vector<std::string>{"open"});
  screen.ui->setSetting("dev_menu.filtering", true);
  screen.frames();
  // The game takes the Enter as the text's end before the menu gets the same key as its confirm.
  screen.ui->setSetting("dev_menu.filtering", false);
  screen.press(input::keys::Return);
  screen.frames();
  CHECK(filterWords().empty());
  screen.frames(Settled);
  screen.press(input::keys::Return);
  screen.frames();
  CHECK(filterWords() == std::vector<std::string>{"open"});
}

TEST_CASE("the evolve list marks the copies of a name as the game says, in every language") {
  struct Shown {
    std::string_view language;
    std::string_view map;
    std::string_view numbered;
  };
  for (const Shown shown : {Shown{"en", "form_1 (NPC)", "form_2 (scene 2)"},
                            Shown{"es", "form_1 (NPC)", "form_2 (escena 2)"},
                            Shown{"fr", "form_1 (PNJ)", "form_2 (scène 2)"},
                            Shown{"ja", "form_1 (NPC)", "form_2 (イベント 2)"}}) {
    CAPTURE(shown.language);
    Screen screen{Menu, shown.language};
    publishGame(*screen.ui);
    publishSpecies(*screen.ui, 3);
    screen.ui->setSetting("dev_menu.species.1.form", std::string{"dev_menu.map_copy"});
    screen.ui->setSetting("dev_menu.species.2.form", std::string{"dev_menu.scene_copy_number"});
    screen.ui->setSetting("dev_menu.species.2.number", 2.0);
    show(screen);
    enterSection(screen, SpeciesSection);
    CHECK(screen.ui->elementText(Menu, "cell-1-name") == "form_0");
    CHECK(screen.ui->elementText(Menu, "cell-2-name") == shown.map);
    CHECK(screen.ui->elementText(Menu, "cell-3-name") == shown.numbered);
  }
}

TEST_CASE("the developer switches page sends the switch and shows what the game took back") {
  for (const bool title : {false, true}) {
    CAPTURE(title);
    Screen screen{Menu};
    publishGame(*screen.ui);
    screen.ui->setSetting("free_exploration", false);
    screen.ui->setSetting("dev_tools", true);
    screen.ui->setSetting("dev_menu.game", !title);
    show(screen);
    // Over the title only the switches' section is there, and the menu opens on it.
    CHECK(screen.ui->elementShown(Menu, "nav-quick") == !title);
    CHECK(screen.ui->elementShown(Menu, "nav-save") == !title);
    enterSection(screen, title ? 0 : SettingsSection);
    CHECK(screen.ui->focusedElementId(Menu) == "option-1");
    CHECK(screen.ui->elementText(Menu, "option-1-name") == "Developer tools");
    CHECK(screen.ui->elementText(Menu, "option-1-value") == "On");
    CHECK(screen.ui->elementText(Menu, "option-2-name") == "Exploration shortcuts (dev)");
    CHECK(screen.ui->elementText(Menu, "option-2-value") == "Off");
    std::ignore = screen.ui->takeCommands();
    screen.press(input::keys::Down);
    screen.press(input::keys::Return);
    screen.frames();
    const std::vector<UiCommand> commands = screen.ui->takeCommands();
    CHECK(std::ranges::any_of(commands, [](const UiCommand& command) {
      return command.name == "free_exploration" && command.value == UiValue{true};
    }));
    screen.ui->setSetting("free_exploration", true);
    screen.frames();
    CHECK(screen.ui->elementText(Menu, "option-2-value") == "On");
    // Back goes to the sections, and from them closes the menu.
    screen.press(input::keys::Backspace);
    CHECK(screen.ui->focusedElementId(Menu) == "nav-settings");
    CHECK(screen.ui->takeCommands().empty());
    screen.press(input::keys::Backspace);
    const std::vector<UiCommand> back = screen.ui->takeCommands();
    CHECK(std::ranges::any_of(
        back, [](const UiCommand& command) { return command.name == "dev_menu_close"; }));
  }
}

TEST_CASE("the developer menu changes each option that the options page does not list") {
  Screen screen{Menu};
  publishGame(*screen.ui);
  show(screen);
  enterSection(screen, SettingsSection);
  goDown(screen, static_cast<int>(Switches));
  std::ignore = screen.ui->takeCommands();
  for (std::size_t index = 0; index < Options.size(); ++index) {
    const std::string option{Options.at(index)};
    CAPTURE(option);
    // The list scrolls under the last row.
    const std::string row = std::format("option-{}", std::min(index + Switches + 1, Rows));
    CHECK(screen.ui->focusedElementId(Menu) == row);
    // Each one is on until the player says otherwise; the chibi style names its models.
    const bool choice = option == "chibi_style";
    CHECK(screen.ui->elementText(Menu, row + "-value") == (choice ? "External" : "Yes"));
    screen.press(input::keys::Return);
    const UiValue changed = choice ? UiValue{std::string{"off"}} : UiValue{false};
    const std::vector<UiCommand> commands = screen.ui->takeCommands();
    REQUIRE(commands.size() == 1);
    CHECK(commands.front().name == option);
    CHECK(commands.front().value == changed);
    screen.ui->setSetting(option, changed);
    screen.frames();
    CHECK(screen.ui->elementText(Menu, row + "-value") != (choice ? "External" : "Yes"));
    screen.press(input::keys::Down);
    screen.frames();
  }
  // The last row puts them all back, and only what changed is sent.
  screen.ui->setSetting("world_map", true);
  CHECK(screen.ui->elementText(Menu, "option-10-name") == "Reset to defaults");
  screen.press(input::keys::Return);
  const std::vector<UiCommand> reset = screen.ui->takeCommands();
  CHECK(reset.size() == Options.size() - 1);
  CHECK(std::ranges::none_of(reset,
                             [](const UiCommand& command) { return command.name == "world_map"; }));
  // The list goes round.
  goDown(screen, 1);
  CHECK(screen.ui->focusedElementId(Menu) == "option-1");
  CHECK(screen.ui->elementText(Menu, "option-1-name") == "Developer tools");
}

TEST_CASE("the developer menu's options keep the last letter of their names") {
  Screen screen{Menu, "de"};
  publishGame(*screen.ui);
  show(screen);
  enterSection(screen, SettingsSection);
  CHECK(screen.ui->elementText(Menu, "option-4-name") == "Pflegemen\u00fc");
}

TEST_CASE("the developer menu's pages fit the window in every skin and language") {
  for (const std::string_view skin : DevMenuSkins) {
    for (const std::string_view language : testlang::ShippedLanguages) {
      CAPTURE(skin);
      CAPTURE(language);
      Screen screen{Menu, language};
      screen.skin(skin);
      publishGame(*screen.ui);
      show(screen);
      for (int section = 0; section < Sections; ++section) {
        CAPTURE(section);
        checkPage(screen, 1280, 720);
        goDown(screen, 1);
      }
    }
  }
}

TEST_CASE("the developer menu shrinks to a window it does not fit in") {
  Screen screen{Menu, "de"};
  publishGame(*screen.ui);
  for (const auto& [width, height] :
       {std::pair{1024, 768}, std::pair{1280, 800}, std::pair{2400, 1080}, std::pair{844, 390}}) {
    CAPTURE(width);
    screen.ui->resize(width, height);
    show(screen);
    checkPage(screen, width, height);
    screen.ui->hide(Menu);
    screen.frames();
  }
}

} // namespace dwe::ui
