#include <dwe/assets/file_system.hpp>
#include <dwe/assets/image.hpp>
#include <dwe/assets/virtual_file_system.hpp>
#include <dwe/core/log.hpp>
#include <dwe/input/action_map.hpp>
#include <dwe/input/input_state.hpp>
#include <dwe/input/keys.hpp>
#include <dwe/localization/catalog.hpp>
#include <dwe/ui/ui.hpp>
#include <dwe/ui/ui_addon.hpp>
#include <dwe/ui/ui_contract.hpp>

#include <doctest/doctest.h>

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstddef>
#include <filesystem>
#include <format>
#include <fstream>
#include <iterator>
#include <limits>
#include <memory>
#include <ranges>
#include <regex>
#include <set>
#include <span>
#include <string>
#include <string_view>
#include <tuple>
#include <utility>
#include <variant>
#include <vector>

#include "UiTestFixture.hpp"

namespace dwe::ui::uitest {

namespace {

// A UI addon in a mod pack: an addon.yaml and the document of the screen it covers, which sends
// one command the game takes and one it does not.
void addUiAddon(Content& content, std::string_view uiApi = "0.9") {
  content.addToMod("ui/addons/big/addon.yaml",
                   std::format("id: big\nname: Big\nversion: 1.0.0\nui_api: \"{}\"\ntype: ui\n"
                               "screens:\n  menu: menu/document\n",
                               uiApi));
  content.addToMod("ui/addons/big/menu/document.rml",
                   "<rml><head><script>function on_show(document) "
                   "local sent = pcall(ui.send, 'quit_game') "
                   "ui.send('opened', sent and 'sent' or 'refused') end"
                   "</script></head><body id='body'>big</body></rml>");
}

} // namespace

TEST_CASE("a UI addon shows the screens it covers, its code sandboxed, and the default UI comes "
          "back") {
  Content content;
  content.add("ui/menu/document.rml", "<rml><head/><body id='body'>default</body></rml>");
  content.add("ui/hud/document.rml", "<rml><head/><body id='body'>hud</body></rml>");
  addUiAddon(content);
  const VirtualFileSystem& files = content.mount();
  auto ui = createUi(files);
  REQUIRE(ui->loadDocument("menu", idOf("ui/menu/document")));
  REQUIRE(ui->loadDocument("hud", idOf("ui/hud/document")));
  const auto found = findUiAddons(files);
  REQUIRE(found.size() == 1);
  REQUIRE(found[0].addon);
  ui->setAddonCommandFilter([](std::string_view name) { return name == "opened"; });
  ui->requestScreen("menu");
  REQUIRE(ui->useUiAddon(*found[0].addon));
  CHECK(ui->uiAddon() == "big");
  CHECK(ui->screenDocument("menu") == "big.menu");
  CHECK(ui->screenDocument("hud") == "hud");
  // The screen shown as it switched shows again, in the addon's document; its code ran sandboxed:
  // the game took the command it lets through, and the other one raised an error.
  CHECK(ui->isScreenOpen("menu"));
  CHECK(ui->elementText("menu", "body") == "big");
  const auto commands = ui->takeCommands();
  REQUIRE(commands.size() == 1);
  CHECK(commands[0].name == "opened");
  CHECK(commands[0].value == UiValue{std::string{"refused"}});
  ui->useDefaultUi();
  CHECK(ui->uiAddon().empty());
  CHECK(ui->screenDocument("menu") == "menu");
  CHECK(ui->isScreenOpen("menu"));
  CHECK(ui->elementText("menu", "body") == "default");
  CHECK_FALSE(ui->isVisible("big.menu"));
  // The UI goes with the addon on.
  REQUIRE(ui->useUiAddon(*found[0].addon));
}

TEST_CASE("a UI addon that does not suit the game changes nothing and says why") {
  Content content;
  content.add("ui/menu/document.rml", "<rml><head/><body id='body'>default</body></rml>");
  addUiAddon(content, ">=0.1 <0.2");
  const VirtualFileSystem& files = content.mount();
  auto ui = createUi(files);
  REQUIRE(ui->loadDocument("menu", idOf("ui/menu/document")));
  const auto found = findUiAddons(files);
  REQUIRE(found.size() == 1);
  REQUIRE(found[0].addon);
  // Another UI API.
  auto used = ui->useUiAddon(*found[0].addon);
  REQUIRE_FALSE(used);
  CHECK(used.error().message.find(uiApiVersionText(CurrentUiApiVersion)) != std::string::npos);
  // A screen the game does not have.
  UiAddon addon = *found[0].addon;
  addon.uiApi = UiApiRange{.minimum = CurrentUiApiVersion,
                           .below = UiApiVersion{.major = CurrentUiApiVersion.major + 1}};
  addon.screens.emplace("nowhere", idOf("ui/addons/big/menu/document"));
  used = ui->useUiAddon(addon);
  REQUIRE_FALSE(used);
  CHECK(used.error().message.find("nowhere") != std::string::npos);
  // A document that cannot load.
  addon.screens.erase("nowhere");
  addon.screens.insert_or_assign("menu", idOf("ui/addons/big/missing/document"));
  used = ui->useUiAddon(addon);
  REQUIRE_FALSE(used);
  // A plugin is no whole UI.
  addon.type = UiAddonType::Plugin;
  CHECK_FALSE(ui->useUiAddon(addon));
  CHECK(ui->uiAddon().empty());
  CHECK(ui->screenDocument("menu") == "menu");
  ui->requestScreen("menu");
  CHECK(ui->elementText("menu", "body") == "default");
}

TEST_CASE("a plugin shows over whichever UI is on, without the focus, until it is removed") {
  Content content;
  content.add("ui/menu/document.rml",
              "<rml><head/><body id='body'><button id='first'>default</button></body></rml>");
  addUiAddon(content);
  content.addToMod("ui/addons/clock/addon.yaml",
                   "id: clock\nname: Clock\nversion: 1.0.0\nui_api: \"0.11\"\ntype: plugin\n"
                   "documents:\n  - corner/document\n");
  content.addToMod("ui/addons/clock/corner/document.rml",
                   "<rml><head><script>function on_show(document) "
                   "local sent = pcall(ui.send, 'quit_game') "
                   "ui.send('opened', sent and 'sent' or 'refused') end"
                   "</script></head><body id='body'>clock</body></rml>");
  const VirtualFileSystem& files = content.mount();
  auto ui = createUi(files);
  REQUIRE(ui->loadDocument("menu", idOf("ui/menu/document")));
  const auto found = findUiAddons(files);
  REQUIRE(found.size() == 2);
  REQUIRE(found[0].addon);
  REQUIRE(found[1].addon);
  const UiAddon& big = *found[0].addon;
  const UiAddon& clock = *found[1].addon;
  ui->setAddonCommandFilter([](std::string_view name) { return name == "opened"; });
  ui->requestScreen("menu", true);
  const std::string focused = ui->focusedElementId("menu");
  REQUIRE(ui->addUiPlugin(clock));
  CHECK(ui->uiPlugins() == std::vector<std::string>{"clock"});
  CHECK(ui->isVisible("clock.corner.document"));
  CHECK(ui->elementText("clock.corner.document", "body") == "clock");
  // The menu keeps the focus and the input.
  CHECK(ui->focusedElementId("menu") == focused);
  CHECK(ui->capturesInput());
  // Its code runs sandboxed, as a UI addon's.
  const auto commands = ui->takeCommands();
  REQUIRE(commands.size() == 1);
  CHECK(commands[0].value == UiValue{std::string{"refused"}});
  ui->closeScreen("menu");
  // Once on, it is on: a second time fails; a whole UI is no plugin, nor a plugin a whole UI.
  CHECK_FALSE(ui->addUiPlugin(clock));
  CHECK_FALSE(ui->addUiPlugin(big));
  CHECK_FALSE(ui->useUiAddon(clock));
  // It stays over another UI and back.
  REQUIRE(ui->useUiAddon(big));
  CHECK(ui->isVisible("clock.corner.document"));
  ui->useDefaultUi();
  CHECK(ui->isVisible("clock.corner.document"));
  ui->removeUiPlugins();
  CHECK(ui->uiPlugins().empty());
  CHECK_FALSE(ui->isVisible("clock.corner.document"));
  // And it goes on again.
  REQUIRE(ui->addUiPlugin(clock));
  CHECK(ui->isVisible("clock.corner.document"));
}

TEST_CASE("an addon's call of a UI API function sends only what the game takes from addons") {
  Content content;
  // An API function that sends whatever it is given, as no real one does: the filter still holds.
  content.add("ui/api/zz_probe.lua",
              "probe = { ask = function(name) ui.send(name) return true end }");
  content.add("ui/menu/document.rml",
              "<rml><head><script>function ask() probe.ask('quit_game') end</script></head>"
              "<body id='body'>default</body></rml>");
  content.addToMod("ui/addons/big/addon.yaml", "id: big\nname: Big\nversion: 1.0.0\n"
                                               "ui_api: \"0.9\"\ntype: ui\n"
                                               "screens:\n  menu: menu/document\n");
  content.addToMod("ui/addons/big/menu/document.rml",
                   "<rml><head><script>function on_show(document) "
                   "local sent, why = pcall(probe.ask, 'quit_game') "
                   "probe.ask('allowed') "
                   "ui.send('opened', sent and 'sent' or tostring(why)) end"
                   "</script></head><body id='body'>big</body></rml>");
  const VirtualFileSystem& files = content.mount();
  auto ui = createUi(files);
  REQUIRE(ui->loadDocument("menu", idOf("ui/menu/document")));
  const auto found = findUiAddons(files);
  REQUIRE(found.size() == 1);
  REQUIRE(found[0].addon);
  ui->setAddonCommandFilter(
      [](std::string_view name) { return name == "opened" || name == "allowed"; });
  REQUIRE(ui->useUiAddon(*found[0].addon));
  ui->requestScreen("menu");
  // The API function ran as the addon: the command the filter lets through went, the other one
  // raised in the addon's code and never reached the game.
  const auto commands = ui->takeCommands();
  REQUIRE(commands.size() == 2);
  CHECK(commands[0].name == "allowed");
  CHECK(commands[1].name == "opened");
  const auto* why = std::get_if<std::string>(&commands[1].value);
  REQUIRE(why != nullptr);
  CHECK(why->find("an addon may not send quit_game") != std::string::npos);
  // The game's own UI calls the same function as before, unfiltered.
  ui->useDefaultUi();
  ui->closeScreen("menu");
  (void)ui->takeCommands();
  REQUIRE(ui->callScript("menu", "ask"));
  CHECK(commandNames(*ui) == std::vector<std::string>{"quit_game"});
}

TEST_CASE("the packs' UI addons are found by folder, and one whose id is not its folder is not "
          "used") {
  Content content;
  addUiAddon(content);
  content.addToMod("ui/addons/other/addon.yaml",
                   "id: elsewhere\nname: Other\nversion: 1.0.0\nui_api: \"0.9\"\ntype: plugin\n"
                   "documents:\n  - clock/document\n");
  content.addToMod("ui/addons/broken/addon.yaml", "id: broken\n");
  const auto found = findUiAddons(content.mount());
  REQUIRE(found.size() == 3);
  CHECK(found[0].folder == "ui/addons/big");
  CHECK(found[0].addon);
  CHECK(found[1].folder == "ui/addons/broken");
  CHECK_FALSE(found[1].addon);
  CHECK(found[2].folder == "ui/addons/other");
  REQUIRE_FALSE(found[2].addon);
  CHECK(found[2].addon.error().message.find("elsewhere") != std::string::npos);
}

} // namespace dwe::ui::uitest
