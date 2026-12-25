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

TEST_CASE("Reset to defaults also puts back the tab's options that only the developer menu lists") {
  Screen screen{"pause_menu", "es"};
  screen.skin("modern");
  screen.ui->setSetting("generous_talk", false);
  screen.ui->setSetting("world_map", false);
  screen.ui->setSetting("care_menu", true);
  screen.ui->setSetting("shop_extras", false);
  openOnOptions(screen);
  CHECK_FALSE(screen.ui->elementShown(Menu, "generous-talk"));
  CHECK_FALSE(screen.ui->elementShown(Menu, "world-map"));
  click(screen, "options-reset");
  std::ignore = screen.ui->takeCommands();
  click(screen, "reset-yes");
  const std::vector<UiCommand> commands = screen.ui->takeCommands();
  CHECK(sent(commands, "generous_talk", UiValue{true}));
  CHECK(sent(commands, "world_map", UiValue{true}));
  CHECK_FALSE(sentAny(commands, "care_menu"));
  // Another tab's.
  CHECK_FALSE(sentAny(commands, "shop_extras"));
}

TEST_CASE("an option added to the list appears on its tab without a row of its own") {
  Screen screen{
      "pause_menu", "en", [](assets::MemoryFileSystem& memory) {
        std::ifstream stream{test_support::classicUiPack() / "ui/common/game_options.lua"};
        std::string script{std::istreambuf_iterator<char>{stream},
                           std::istreambuf_iterator<char>{}};
        script += R"lua(
game_options[#game_options + 1] = {
  id = "movement", setting = "movement", label = "pause_menu.movement",
  values = { "keys", "mouse" }, texts = "pause_menu.movement", default = "keys",
}
)lua";
        memory.addFile(std::filesystem::path{fixture::ClassicUiRoot} / "ui/common/game_options.lua",
                       script);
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

TEST_CASE("options.value_of keeps a value inside the option's rules, else gives its default") {
  constexpr std::string_view Probe = R"(<rml><head><script>
function probe()
  local range = { min = 1, max = 9, default = 4 }
  ui.send("rounded", options.value_of(range, 3.6))
  ui.send("clamped", options.value_of(range, 12))
  ui.send("range_default", options.value_of(range, "high"))
  local list = { values = { "off", "sun" }, default = "sun" }
  ui.send("known", options.value_of(list, "off"))
  ui.send("unknown", options.value_of(list, "moon"))
  local toggle = { default = true }
  ui.send("switch", options.value_of(toggle, false))
  ui.send("toggle_default", options.value_of(toggle, 7))
end
</script></head><body/></rml>)";
  Screen screen{"option_rules", "en", [&](assets::MemoryFileSystem& memory) {
                  memory.addFile("packs/ui_classic/ui/option_rules/document.rml",
                                 std::string{Probe});
                }};
  REQUIRE(screen.ui->callScript("option_rules", "probe"));
  const std::vector<UiCommand> commands = screen.ui->takeCommands();
  CHECK(sent(commands, "rounded", UiValue{4.0}));
  CHECK(sent(commands, "clamped", UiValue{9.0}));
  CHECK(sent(commands, "range_default", UiValue{4.0}));
  CHECK(sent(commands, "known", UiValue{std::string{"off"}}));
  CHECK(sent(commands, "unknown", UiValue{std::string{"sun"}}));
  CHECK(sent(commands, "switch", UiValue{false}));
  CHECK(sent(commands, "toggle_default", UiValue{true}));
}

} // namespace dwe::ui::optionstest
