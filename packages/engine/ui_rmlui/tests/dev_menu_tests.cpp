// The developer menu (apps/docs/modules/apps/game.md, «Developer tools»): its first page offers the
// developer switches and the Techniques entry, which runs learn_all and says what it did, in every
// skin and language, and the whole page stays inside the window. Over the title it shows only the
// switches.

#include <doctest/doctest.h>

#include <algorithm>
#include <cstddef>
#include <format>
#include <string>
#include <string_view>
#include <tuple>
#include <utility>
#include <variant>
#include <vector>

#include "game_pack_fixture.hpp"

namespace dwe::ui {
namespace {

using fixture::Screen;

constexpr std::string_view Menu = "dev_menu";
constexpr float Width = 1280.0F;
constexpr float Height = 720.0F;

std::vector<std::string> runLines(const std::vector<UiCommand>& commands) {
  std::vector<std::string> lines;
  for (const UiCommand& command : commands) {
    if (command.name == "dev_menu_run") {
      lines.push_back(std::get<std::string>(command.value));
    }
  }
  return lines;
}

} // namespace

TEST_CASE("the developer menu's Techniques entry runs learn_all and says so, in every skin") {
  for (const std::string_view skin : {"original", "modern", "pixel", "devvago"}) {
    for (const std::string_view language : {"en", "es"}) {
      CAPTURE(skin);
      CAPTURE(language);
      Screen screen{Menu, language};
      screen.skin(skin);
      screen.ui->show(Menu, true);
      screen.frames();
      std::ignore = screen.ui->takeCommands();
      const bool english = language == "en";
      CHECK(screen.ui->elementText(Menu, "entry-1") ==
            (english ? "Developer settings" : "Ajustes de desarrollo"));
      CHECK(screen.ui->elementText(Menu, "entry-8") == (english ? "Techniques" : "Técnicas"));
      CHECK(screen.ui->elementText(Menu, "entry-10") == (english ? "Save now" : "Guardar ahora"));
      // Every entry of the first page, the last one and the way back in the window.
      for (const std::string_view id : {"entry-1", "entry-10", "back", "done"}) {
        CAPTURE(id);
        const auto rect = screen.ui->elementRect(Menu, id);
        REQUIRE(rect.has_value());
        CHECK(rect->top >= 0.0F);
        CHECK(rect->bottom <= Height);
        CHECK(rect->right <= Width);
      }
      CHECK(screen.ui->elementShown(Menu, "entry-10"));
      // Down seven times from the first entry reaches Techniques.
      for (int step = 0; step < 7; ++step) {
        screen.press(input::keys::Down);
      }
      screen.frames();
      CHECK(screen.ui->focusedElementId(Menu) == "entry-8");
      screen.press(input::keys::Return);
      screen.frames();
      CHECK(runLines(screen.ui->takeCommands()) == std::vector<std::string>{R"(learn_all(""))"});
      CHECK(screen.ui->elementText(Menu, "done") ==
            (english ? "Learned every technique it can" : "Aprendió todas las técnicas que puede"));
      // The menu stays open, on the same entry.
      CHECK(screen.ui->focusedElementId(Menu) == "entry-8");
    }
  }
}

TEST_CASE("a list page of the developer menu leaves the first page's last two slots empty") {
  Screen screen{Menu};
  screen.ui->setSetting("dev_menu.species.count", 12.0);
  for (int index = 0; index < 12; ++index) {
    screen.ui->setSetting(std::format("dev_menu.species.{}.id", index),
                          std::format("form_{}", index));
    screen.ui->setSetting(std::format("dev_menu.species.{}.name", index), std::string{});
  }
  screen.ui->show(Menu, true);
  screen.frames();
  // Evolve, the seventh entry.
  for (int step = 0; step < 6; ++step) {
    screen.press(input::keys::Down);
  }
  screen.press(input::keys::Return);
  screen.frames();
  CHECK(screen.ui->elementText(Menu, "entry-8") == "form_7");
  CHECK(screen.ui->elementShown(Menu, "entry-8"));
  CHECK_FALSE(screen.ui->elementShown(Menu, "entry-9"));
  CHECK_FALSE(screen.ui->elementShown(Menu, "entry-10"));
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
    screen.ui->setSetting("dev_menu.species.count", 3.0);
    const std::vector<std::pair<std::string, double>> forms{
        {"", 0.0}, {"dev_menu.map_copy", 0.0}, {"dev_menu.scene_copy_number", 2.0}};
    for (int index = 0; index < 3; ++index) {
      const auto& [form, number] = forms.at(static_cast<std::size_t>(index));
      screen.ui->setSetting(std::format("dev_menu.species.{}.id", index),
                            std::format("form_{}", index));
      screen.ui->setSetting(std::format("dev_menu.species.{}.name", index), std::string{});
      screen.ui->setSetting(std::format("dev_menu.species.{}.form", index), form);
      screen.ui->setSetting(std::format("dev_menu.species.{}.number", index), number);
    }
    screen.ui->show(Menu, true);
    screen.frames();
    for (int step = 0; step < 6; ++step) {
      screen.press(input::keys::Down);
    }
    screen.press(input::keys::Return);
    screen.frames();
    CHECK(screen.ui->elementText(Menu, "entry-1") == "form_0");
    CHECK(screen.ui->elementText(Menu, "entry-2") == shown.map);
    CHECK(screen.ui->elementText(Menu, "entry-3") == shown.numbered);
  }
}

TEST_CASE("the developer switches page sends the switch and shows what the game took back") {
  for (const bool title : {false, true}) {
    CAPTURE(title);
    Screen screen{Menu};
    screen.ui->setSetting("free_exploration", false);
    screen.ui->setSetting("dev_tools", true);
    if (title) {
      screen.ui->setSetting("dev_menu.game", false);
    }
    screen.ui->show(Menu, true);
    screen.frames();
    if (!title) {
      CHECK(screen.ui->elementText(Menu, "entry-1") == "Developer settings");
      screen.press(input::keys::Return);
      screen.frames();
    }
    // Over the title the menu opens on the switches and has nothing else.
    CHECK(screen.ui->elementText(Menu, "entry-1") == "Developer tools: On");
    CHECK(screen.ui->elementText(Menu, "entry-2") == "Exploration shortcuts (dev): Off");
    CHECK_FALSE(screen.ui->elementShown(Menu, "entry-3"));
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
    CHECK(screen.ui->elementText(Menu, "entry-2") == "Exploration shortcuts (dev): On");
    // Back closes the menu over the title and returns to the first page in a game.
    screen.press(input::keys::Backspace);
    screen.frames();
    const std::vector<UiCommand> back = screen.ui->takeCommands();
    const bool closed = std::ranges::any_of(
        back, [](const UiCommand& command) { return command.name == "dev_menu_close"; });
    CHECK(closed == title);
  }
}

} // namespace dwe::ui
