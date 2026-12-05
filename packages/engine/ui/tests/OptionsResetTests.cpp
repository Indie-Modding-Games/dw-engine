#include <InputKeys.hpp>
#include <UiMinimap.hpp>

#include <doctest/doctest.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <initializer_list>
#include <iterator>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <tuple>
#include <variant>
#include <vector>

#include "OptionsMenuFixture.hpp"

namespace dwe::ui::optionstest {

TEST_CASE("Reset to defaults asks first and puts back only the shown tab's options") {
  for (const std::string_view skin : {"original", "modern"}) {
    CAPTURE(skin);
    Screen screen{"pause_menu", "es"};
    screen.skin(skin);
    screen.ui->setSetting("shadows", std::string{"off"});
    screen.ui->setSetting("enhanced_lighting", false);
    screen.ui->setSetting("vsync", false);
    screen.ui->setSetting("fullscreen", true);
    screen.ui->setSetting("music_volume", 3.0);
    openOnOptions(screen);
    screen.press(input::keys::E);
    // Up from the first row reaches the game's actions over the tabs, and on round to the actions
    // under the list.
    expectFocusAfter(screen, input::keys::Up, "options-save");
    expectFocusAfter(screen, input::keys::Up, "options-back");
    expectFocusAfter(screen, input::keys::Up, "options-reset");
    CHECK(screen.ui->elementText(Menu, "option-help").contains("Pregunta"));
    std::ignore = screen.ui->takeCommands();
    screen.press(input::keys::Space);
    CHECK_FALSE(screen.ui->elementHasClass(Menu, "reset-confirm", "hidden"));
    CHECK(screen.ui->elementText(Menu, "reset-question").contains("Gráficos"));
    CHECK(screen.ui->focusedElementId(Menu) == "reset-no");
    // While it asks, the tabs and the rows wait.
    screen.press(input::keys::E);
    CHECK(screen.ui->elementHasClass(Menu, "tab-graphics", "selected"));
    // Cancel (Ctrl) answers no: nothing is sent and the menu stays.
    screen.press(input::keys::LeftCtrl);
    CHECK(screen.ui->elementHasClass(Menu, "reset-confirm", "hidden"));
    CHECK(screen.ui->isVisible(Menu));
    CHECK(screen.ui->focusedElementId(Menu) == "options-reset");
    CHECK(screen.ui->takeCommands().empty());

    screen.press(input::keys::Space);
    expectFocusAfter(screen, input::keys::Left, "reset-yes");
    screen.press(input::keys::Space);
    CHECK(screen.ui->elementHasClass(Menu, "reset-confirm", "hidden"));
    const std::vector<UiCommand> commands = screen.ui->takeCommands();
    CHECK(sent(commands, "shadows", UiValue{std::string{"sun"}}));
    CHECK(sent(commands, "enhanced_lighting", UiValue{true}));
    CHECK(sent(commands, "vsync", UiValue{true}));
    // The window mode is the player's own choice, and the other tabs are left alone.
    CHECK_FALSE(sentAny(commands, "fullscreen"));
    CHECK_FALSE(sentAny(commands, "music_volume"));
    // What already has its default is not sent again.
    CHECK_FALSE(sentAny(commands, "vivid_colors"));
  }
}

TEST_CASE("an option added to the list appears on its tab without a row of its own") {
  Screen screen{"pause_menu", "en", [](assets::MemoryFileSystem& memory) {
                  std::ifstream stream{std::filesystem::path{DWE_GAME_PACK} /
                                       "ui/common/game_options.lua"};
                  std::string script{std::istreambuf_iterator<char>{stream},
                                     std::istreambuf_iterator<char>{}};
                  script += R"lua(
game_options[#game_options + 1] = {
  id = "movement", setting = "movement", label = "pause_menu.movement",
  values = { "keys", "mouse" }, texts = "pause_menu.movement", default = "keys",
}
)lua";
                  memory.addFile("packs/game/ui/common/game_options.lua", script);
                }};
  openOnOptions(screen);
  // Without a tab it joins the Game tab, after its rows.
  CHECK_FALSE(screen.ui->elementHasClass(Menu, "movement", "hidden"));
  CHECK(screen.ui->elementText(Menu, "movement-value") == "pause_menu.movement.keys");
  std::ignore = screen.ui->takeCommands();
  adjust(screen, "movement", 1);
  CHECK(sent(screen.ui->takeCommands(), "movement", UiValue{std::string{"mouse"}}));
}

TEST_CASE("the developer switches are in no player menu: options in a game and over the title") {
  for (const bool title : {false, true}) {
    CAPTURE(title);
    Screen screen{"pause_menu", "en"};
    screen.skin("modern");
    if (title) {
      openAtTitle(screen);
    } else {
      openOnOptions(screen);
    }
    for (const Tab& tab : Tabs) {
      showTab(screen, tab.id);
      CHECK_FALSE(screen.ui->elementShown(Menu, "free-exploration"));
      CHECK_FALSE(screen.ui->elementShown(Menu, "dev-tools"));
      for (const std::string_view row : tab.rows) {
        const std::string label = screen.ui->elementText(Menu, std::string{row} + "-label");
        CAPTURE(label);
        CHECK_FALSE(label.contains("xploration shortcuts"));
        CHECK_FALSE(label.contains("eveloper"));
      }
    }
  }
}

} // namespace dwe::ui::optionstest
