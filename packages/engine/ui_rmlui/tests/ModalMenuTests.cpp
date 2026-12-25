#include <ActionMap.hpp>
#include <AssetsImage.hpp>
#include <CoreLog.hpp>
#include <FileSystem.hpp>
#include <InputKeys.hpp>
#include <InputState.hpp>
#include <LocalizationCatalog.hpp>
#include <Ui.hpp>
#include <UiAddon.hpp>
#include <UiContractEntry.hpp>
#include <VirtualFileSystem.hpp>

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

// A UI with two documents and their scripts: a menu with an entry and a page with a slot.
std::unique_ptr<Ui> menuAndPage(Content& content, std::string_view menuScript,
                                std::string_view pageScript) {
  content.add("ui/menu/document.rml",
              std::format("<rml><head><script>{}</script></head><body><button id=\"entry\">Entry"
                          "</button></body></rml>",
                          menuScript));
  content.add("ui/page/document.rml",
              std::format("<rml><head><script>{}</script></head><body><button id=\"slot\">Slot"
                          "</button></body></rml>",
                          pageScript));
  auto ui = createUi(content.mount());
  loadDocuments(*ui, {"menu", "page"});
  return ui;
}

} // namespace

TEST_CASE("a modal document takes the navigation and confirm clicks the focused entry") {
  Content content;
  auto ui = testDocumentUi(content);
  input::InputState input{input::defaultActionMap()};

  ui->setMenuDocument("test");
  press(*ui, input, input::keys::Tab);
  CHECK(ui->isVisible("test"));
  CHECK(ui->capturesInput());
  CHECK(ui->focusedElementId("test") == "first");

  press(*ui, input, input::keys::Down);
  CHECK(ui->focusedElementId("test") == "second");
  press(*ui, input, input::keys::Return);
  auto commands = ui->takeCommands();
  REQUIRE(commands.size() == 1);
  CHECK(commands[0].value == UiValue{std::string{"second"}});

  // Without an on_action handler, cancel closes the document.
  press(*ui, input, input::keys::LeftCtrl);
  CHECK_FALSE(ui->isVisible("test"));
  CHECK_FALSE(ui->capturesInput());
}

TEST_CASE("a shut menu does not open on the menu action, and opens again once let go") {
  // The walking state's tick (tamer.c:520) opens the game menu only while nothing holds the player.
  Content content;
  auto ui = testDocumentUi(content);
  input::InputState input{input::defaultActionMap()};

  ui->setMenuDocument("test");
  ui->setMenuShut(true);
  press(*ui, input, input::keys::Tab);
  CHECK_FALSE(ui->isVisible("test"));
  CHECK_FALSE(ui->capturesInput());

  ui->setMenuShut(false);
  press(*ui, input, input::keys::Tab);
  CHECK(ui->isVisible("test"));
  // Shut while open, the menu still closes as it did.
  ui->setMenuShut(true);
  press(*ui, input, input::keys::LeftCtrl);
  CHECK_FALSE(ui->isVisible("test"));
}

TEST_CASE("a menu a script shows modal again takes the navigation back") {
  // game_menu.c tickTriangleMenu: cancelling out of the bag or the partner's page returns to a menu
  // that still answers the pad. A plain ui.show would leave it on screen without any input.
  Content content;
  auto ui = menuAndPage(content, R"lua(
function to_page() ui.hide("menu") ui.show("page", true) end
)lua",
                        R"lua(
function on_action(document, action)
  if action == "cancel" then ui.hide("page") ui.show("menu", true) return true end
  return false
end
)lua");
  input::InputState input{input::defaultActionMap()};

  ui->setMenuDocument("menu");
  press(*ui, input, input::keys::Tab);
  REQUIRE(ui->isVisible("menu"));
  REQUIRE(ui->callScript("menu", "to_page"));
  CHECK(ui->isVisible("page"));
  CHECK(ui->capturesInput());

  press(*ui, input, input::keys::LeftCtrl);
  CHECK_FALSE(ui->isVisible("page"));
  CHECK(ui->isVisible("menu"));
  CHECK(ui->capturesInput());
  // The menu answers again: cancel closes it.
  press(*ui, input, input::keys::LeftCtrl);
  CHECK_FALSE(ui->isVisible("menu"));
  CHECK_FALSE(ui->capturesInput());
}

TEST_CASE("a document shown with arguments reads them in on_show, and an empty table without") {
  // ui.show(name, modal, args): one menu tells the next where to start without a setting of the
  // game in between (apps/docs/modding/ui-api.md).
  Content content;
  auto ui = menuAndPage(content, R"lua(
function open_page() ui.show("page", true, {entry = "items", step = 2.5, back = true}) end
function open_with_function() ui.show("page", true, {entry = function() end}) end
function open_with_list() ui.show("page", true, {"items"}) end
)lua",
                        R"lua(
function on_show(document, args)
  local seen = {}
  for name, value in pairs(args) do
    seen[#seen + 1] = name .. "=" .. tostring(value)
  end
  table.sort(seen)
  ui.send("shown", table.concat(seen, " "))
end
)lua");
  const auto shownWith = [&] {
    const auto commands = ui->takeCommands();
    REQUIRE(commands.size() == 1);
    CHECK(commands[0].name == "shown");
    const auto* text = std::get_if<std::string>(&commands[0].value);
    REQUIRE(text != nullptr);
    return *text;
  };

  REQUIRE(ui->callScript("menu", "open_page"));
  CHECK(ui->isVisible("page"));
  CHECK(shownWith() == "back=true entry=items step=2.5");

  ui->hide("page");
  ui->show("page", true);
  CHECK(shownWith() == "");

  // Only named switches, numbers and texts: anything else is the script's error, and nothing shows.
  ui->hide("page");
  CHECK_FALSE(ui->callScript("menu", "open_with_function"));
  CHECK_FALSE(ui->callScript("menu", "open_with_list"));
  CHECK_FALSE(ui->isVisible("page"));
  CHECK(ui->takeCommands().empty());
}

TEST_CASE("a script sounds the original boxes and reads where an element is") {
  // ui.c: createAnimatedUIBox plays playSound(0, 0), renderUIBoxAnim playSound(0, 1); the tech
  // page's help opens with playSound(0, 3), the confirm sound (game_menu.c: tickDigimonMenu).
  Content content;
  content.add("ui/box/document.rml", R"rml(<rml><head><style>
body { width: 100%; height: 100%; }
#box { position: absolute; left: 30dp; top: 60dp; width: 90dp; height: 45dp; }
</style><script>
function sound() ui.cue("box_open") ui.cue("box_close") ui.cue("confirm") end
function wrong() ui.cue("boom") end
local root
function on_show(document) root = document end
function measure()
  local left, top, width, height = root:get("box"):rect()
  ui.send("rect", string.format("%d %d %d %d", left, top, width, height))
end
</script></head><body><div id="box"/></body></rml>)rml");
  auto ui = createUi(content.mount());
  REQUIRE(ui->loadDocument("box", idOf("ui/box/document")));
  ui->show("box");
  REQUIRE(ui->callScript("box", "sound"));
  CHECK(ui->takeCues() == std::vector<UiCue>{UiCue::BoxOpen, UiCue::BoxClose, UiCue::Confirm});
  CHECK_FALSE(ui->callScript("box", "wrong"));
  CHECK(ui->takeCues().empty());
  ui->update();
  REQUIRE(ui->callScript("box", "measure"));
  const auto commands = ui->takeCommands();
  REQUIRE(commands.size() == 1);
  CHECK(commands[0].value == UiValue{std::string{"30 60 90 45"}});
}

TEST_CASE("a resting pointer does not take the focus back from the keyboard") {
  Content content;
  auto ui = testDocumentUi(content);
  input::InputState input{input::defaultActionMap()};
  ui->show("test", true);
  frame(*ui, input);
  const auto first = ui->elementCenter("test", "first");
  REQUIRE(first.has_value());
  const Ui::Point firstAt = first.value_or(Ui::Point{});
  ui->handleEvent(platform::MouseMoved{.x = firstAt.x, .y = firstAt.y});
  CHECK(ui->focusedElementId("test") == "first");
  press(*ui, input, input::keys::Down);
  CHECK(ui->focusedElementId("test") == "second");
  // The hand on the mouse trembles: the pointer stays on the same entry, so the focus stays where
  // it is.
  ui->handleEvent(platform::MouseMoved{.x = firstAt.x + 1.0F, .y = firstAt.y});
  CHECK(ui->focusedElementId("test") == "second");
  // Onto another entry and back: the focus follows.
  const auto second = ui->elementCenter("test", "second");
  REQUIRE(second.has_value());
  ui->handleEvent(platform::MouseMoved{.x = second.value_or(Ui::Point{}).x,
                                       .y = second.value_or(Ui::Point{}).y});
  ui->handleEvent(platform::MouseMoved{.x = firstAt.x, .y = firstAt.y});
  CHECK(ui->focusedElementId("test") == "first");
}

TEST_CASE("losing the window focus releases the buttons held over the UI, without a click") {
  Content content;
  auto ui = testDocumentUi(content);
  ui->show("test", true);
  ui->update();
  const auto first = ui->elementCenter("test", "first");
  REQUIRE(first.has_value());
  moveTo(*ui, first.value_or(Ui::Point{}));
  CHECK(leftButton(*ui, true));
  CHECK_FALSE(ui->handleEvent(platform::FocusLost{}));
  // The release never comes; the next press and release are a whole new click, and the lost one
  // sent nothing.
  CHECK(ui->takeCommands().empty());
  moveTo(*ui, first.value_or(Ui::Point{}));
  CHECK(leftButton(*ui, true));
  CHECK(leftButton(*ui, false));
  const auto commands = ui->takeCommands();
  REQUIRE(commands.size() == 1);
  CHECK(commands[0].value == UiValue{std::string{"first"}});
}

TEST_CASE("a movement key moves in a menu and sounds once, though it is also a stance") {
  Content content;
  content.add("ui/box/document.rml", R"rml(<rml><head><style>
body { width: 100%; height: 100%; }
</style><script>
function on_action(_, action) ui.send("action", action) return true end
</script></head><body></body></rml>)rml");
  auto ui = createUi(content.mount());
  REQUIRE(ui->loadDocument("box", idOf("ui/box/document")));
  ui->show("box", true);
  input::InputState input{input::defaultActionMap()};
  ui->tick(input, 1.0 / 60.0);
  std::ignore = ui->takeCues();
  press(*ui, input, input::keys::W);
  const auto commands = ui->takeCommands();
  REQUIRE(commands.size() == 2);
  CHECK(commands[0].value == UiValue{std::string{"up"}});
  CHECK(commands[1].value == UiValue{std::string{"battle_stance_aggressive"}});
  CHECK(ui->takeCues() == std::vector<UiCue>{UiCue::Move});
}

} // namespace dwe::ui::uitest
