#include <ActionMap.hpp>
#include <InputState.hpp>
#include <LocalizationCatalog.hpp>
#include <Ui.hpp>
#include <VirtualFileSystem.hpp>

#include <doctest/doctest.h>

#include <cstddef>
#include <format>
#include <string>
#include <string_view>
#include <vector>

#include "SkinSwitchFixture.hpp"

namespace dwe::ui::skintest {

TEST_CASE("a live switch restyles every document in place and keeps its state") {
  Content content;
  const SkinnedUi skinned{content, "en"};
  const auto& ui = skinned.ui;
  loadScreens(*ui);
  ui->setSetting("language", std::string{"en"});
  input::InputState input{input::defaultActionMap()};
  ui->show("hud");
  ui->show("main_menu", true);
  frame(*ui, input);
  // Continue is greyed without a save: down goes to the online versus, the co-op room, then to
  // Options.
  press(*ui, input, input::keys::Down);
  press(*ui, input, input::keys::Down);
  press(*ui, input, input::keys::Down);
  REQUIRE(ui->focusedElementId("main_menu") == "options");
  const std::vector<std::string> modern = textColours(*ui);
  CHECK_FALSE(modern.front().empty());

  REQUIRE(ui->setSkin("test_contrast"));
  frame(*ui, input);
  CHECK(ui->skin() == "test_contrast");
  const std::vector<std::string> contrast = textColours(*ui);
  for (std::size_t screen = 0; screen < Screens.size(); ++screen) {
    CAPTURE(Screens.at(screen));
    CHECK(contrast.at(screen) != modern.at(screen));
    CHECK(contrast.at(screen) == contrast.front());
  }
  // The documents stayed: the menu is still open on the same entry, with its texts.
  CHECK(ui->isVisible("main_menu"));
  CHECK(ui->focusedElementId("main_menu") == "options");
  CHECK(ui->elementText("main_menu", "options") == "Options");

  REQUIRE(ui->setSkin("modern"));
  frame(*ui, input);
  CHECK(textColours(*ui) == modern);

  CHECK_FALSE(ui->setSkin("missing"));
  CHECK(ui->skin() == "modern");
}

TEST_CASE("a skin that lays a screen out with its own document keeps the screen's ids and script") {
  Content content;
  addFramedTestScreen(content);
  const SkinnedUi skinned{content, "en"};
  const auto& ui = skinned.ui;
  REQUIRE(ui->loadDocument("test", idOf("ui/test/document")));
  ui->show("test");
  CHECK(ui->elementText("test", "label") == "own");

  REQUIRE(ui->setSkin("framed"));
  CHECK(ui->isVisible("test"));
  CHECK(ui->elementText("test", "label") == "framed");
  REQUIRE(ui->callScript("test", "greet"));
  CHECK(ui->takeCommands().size() == 1);

  REQUIRE(ui->setSkin("modern"));
  CHECK(ui->elementText("test", "label") == "own");
}

TEST_CASE("a switch whose document cannot load goes back to the skin the UI had and fails") {
  Content content;
  addFramedTestScreen(content);
  const SkinnedUi skinned{content, "en"};
  const auto& ui = skinned.ui;
  loadScreens(*ui);
  REQUIRE(ui->loadDocument("test", idOf("ui/test/document")));
  ui->show("test");
  ui->update();
  const std::vector<std::string> modern = textColours(*ui);

  // The replacement document is gone after the packs were read.
  content.memory.removeFile("packs/tests/ui/skins/framed/test/document.rml");
  const auto switched = ui->setSkin("framed");
  REQUIRE_FALSE(switched.has_value());
  CHECK(switched.error().message.contains("modern"));
  CHECK(ui->skin() == "modern");
  CHECK(ui->isVisible("test"));
  CHECK(ui->elementText("test", "label") == "own");
  ui->update();
  CHECK(textColours(*ui) == modern);
  REQUIRE(ui->setSkin("test_contrast"));
}

TEST_CASE(
    "a failed switch with two documents to replace keeps both on their own document and look, shown once") {
  Content content;
  constexpr std::string_view ShowingLogic = "function on_show(document) ui.send('shown') end\n";
  for (const std::string_view screen : {"first", "second"}) {
    content.add(std::format("ui/{}/document.rml", screen), TestDocument);
    content.add(std::format("ui/{}/logic.lua", screen), ShowingLogic);
    content.add(std::format("ui/skins/framed/{}/document.rml", screen),
                std::format("<rml><head><script src='/ui/{}/logic.lua'/></head>"
                            "<body><div><p id='label'>framed</p></div></body></rml>",
                            screen));
  }
  content.add("ui/skins/framed/skin.yaml",
              "id: framed\nname: ui_skin.framed\nextends: modern\nscreens:\n"
              "  first:\n    document: ui/skins/framed/first/document\n"
              "  second:\n    document: ui/skins/framed/second/document\n");
  const SkinnedUi skinned{content, "en"};
  const auto& ui = skinned.ui;
  for (const std::string_view screen : {"first", "second"}) {
    REQUIRE(ui->loadDocument(screen, idOf(std::format("ui/{}/document", screen))));
    ui->show(screen);
  }
  ui->update();
  const std::string modern = ui->styleProperty("first", "", "color");
  static_cast<void>(ui->takeCommands());

  // The first replacement loads; the second is gone after the packs were read.
  content.memory.removeFile("packs/tests/ui/skins/framed/second/document.rml");
  const auto switched = ui->setSkin("framed");
  REQUIRE_FALSE(switched.has_value());
  CHECK(switched.error().message.contains("second"));
  CHECK(ui->skin() == "modern");
  ui->update();
  for (const std::string_view screen : {"first", "second"}) {
    CAPTURE(screen);
    CHECK(ui->isVisible(screen));
    CHECK(ui->elementText(screen, "label") == "own");
    CHECK(ui->styleProperty(screen, "", "color") == modern);
  }
  // Nothing was swapped, so nothing was shown again.
  CHECK(ui->takeCommands().empty());
}

// A replacement document with the game's script, a script of its own, an inline script and an event
// attribute.
constexpr std::string_view OwnLuaDocument =
    "<rml><head><script src='/ui/test/logic.lua'/><script src='own.lua'/>"
    "<script>ui.send('inline')</script></head><body>"
    "<p id='label'>replaced</p>"
    "<button id='first' autofocus='autofocus' "
    "onclick=\"ui.send('pressed')\">One</button></body></rml>";

TEST_CASE("a mod's skin lays a screen out with the game's script, but none of its own Lua runs") {
  Content content;
  content.add("ui/test/document.rml", TestDocument);
  content.add("ui/test/logic.lua", TestLogic);
  content.addToMod("ui/skins/modded/skin.yaml",
                   "id: modded\nname: ui_skin.modern\nextends: modern\nscreens:\n"
                   "  test:\n    document: ui/skins/modded/test/document\n");
  content.addToMod("ui/skins/modded/test/document.rml", OwnLuaDocument);
  content.addToMod("ui/skins/modded/test/own.lua", "function greet() ui.send('hijacked') end\n");
  // The same skin in an engine pack, to show the same document's Lua does run there.
  content.add("ui/skins/trusted/skin.yaml",
              "id: trusted\nname: ui_skin.modern\nextends: modern\nscreens:\n"
              "  test:\n    document: ui/skins/trusted/test/document\n");
  content.add("ui/skins/trusted/test/document.rml", OwnLuaDocument);
  const SkinnedUi skinned{content, "en"};
  const auto& ui = skinned.ui;
  REQUIRE(ui->loadDocument("test", idOf("ui/test/document")));
  ui->show("test", true);
  REQUIRE(ui->setSkin("modded"));
  CHECK(ui->elementText("test", "label") == "replaced");
  // The inline script did not run, and the game's greet is the one that answers, not the mod's
  // own.lua.
  CHECK(ui->takeCommands().empty());
  REQUIRE(ui->callScript("test", "greet"));
  const auto greeted = ui->takeCommands();
  REQUIRE(greeted.size() == 1);
  CHECK(greeted[0].name == "greeted");
  // Neither does its onclick, though the click reaches the button.
  input::InputState input{input::defaultActionMap()};
  frame(*ui, input);
  CHECK(clickElement(*ui, "test", "first"));
  CHECK(ui->takeCommands().empty());

  REQUIRE(ui->setSkin("trusted"));
  frame(*ui, input);
  CHECK(clickElement(*ui, "test", "first"));
  std::vector<std::string> names;
  for (const UiCommand& command : ui->takeCommands()) {
    names.push_back(command.name);
  }
  CHECK(names == std::vector<std::string>{"inline", "pressed"});
}

} // namespace dwe::ui::skintest
