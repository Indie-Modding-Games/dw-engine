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

TEST_CASE("a mod's document loads and runs the game's scripts, but none of its own Lua") {
  const LogLines log;
  Content content;
  content.add("ui/test/logic.lua", TestLogic);
  content.addToMod("ui/modded/document.rml", ModDocument);
  content.addToMod("ui/modded/own.lua", "function greet() ui.send('hijacked') end");
  auto ui = createUi(content.mount());
  REQUIRE(ui->loadDocument("modded", idOf("ui/modded/document")));
  ui->show("modded");
  // The game's logic.lua ran; the mod's own.lua, its inline script and its onclick did not.
  CHECK(commandNames(*ui).empty());
  REQUIRE(ui->callScript("modded", "greet", std::array<std::string, 1>{"lua"}));
  CHECK(commandNames(*ui) == std::vector<std::string>{"greeted"});
  input::InputState input{input::defaultActionMap()};
  ui->show("modded", true);
  frame(*ui, input);
  CHECK(click(*ui, input, "modded", "first"));
  CHECK(commandNames(*ui).empty());
  CHECK(log.count(
            "the engine script ui/modded/own comes from the pack 'mod' (a mod, mods layer)") == 1);
  // One line for the document, however many inline scripts and attributes it has.
  CHECK(
      log.count(
          "the document ui/modded/document comes from the pack 'mod' (a mod, mods layer); its inline scripts "
          "and event attributes do not run") == 1);
}

TEST_CASE(
    "a mod that declares the base layer is still a mod: none of its own Lua runs as the engine") {
  const LogLines log;
  Content content{"base"};
  content.add("ui/test/logic.lua", TestLogic);
  content.addToMod("ui/modded/document.rml", ModDocument);
  content.addToMod("ui/modded/own.lua", "function greet() ui.send('hijacked') end");
  auto ui = createUi(content.mount());
  REQUIRE(ui->loadDocument("modded", idOf("ui/modded/document")));
  ui->show("modded");
  // The game's logic.lua ran; the mod's own.lua, its inline script and its onclick did not.
  CHECK(commandNames(*ui).empty());
  input::InputState input{input::defaultActionMap()};
  ui->show("modded", true);
  frame(*ui, input);
  CHECK(click(*ui, input, "modded", "first"));
  CHECK(commandNames(*ui).empty());
  CHECK(log.count(
            "the engine script ui/modded/own comes from the pack 'mod' (a mod, base layer)") == 1);
  CHECK(
      log.count(
          "the document ui/modded/document comes from the pack 'mod' (a mod, base layer); its inline "
          "scripts and event attributes do not run") == 1);
}

TEST_CASE("a dev pack is one of the engine's own: its documents run their Lua") {
  Content content;
  content.addToDev("ui/test/document.rml", TestDocument);
  content.addToDev("ui/test/logic.lua", TestLogic);
  auto ui = createUi(content.mount());
  REQUIRE(ui->loadDocument("test", idOf("ui/test/document")));
  REQUIRE(ui->callScript("test", "greet", std::array<std::string, 1>{"lua"}));
  CHECK(commandNames(*ui) == std::vector<std::string>{"greeted"});
  input::InputState input{input::defaultActionMap()};
  ui->show("test", true);
  frame(*ui, input);
  CHECK(click(*ui, input, "test", "second"));
  CHECK(commandNames(*ui) == std::vector<std::string>{"pressed"});
}

TEST_CASE("a game document does not run a script that a mod overrides, and runs the rest") {
  const LogLines log;
  Content content;
  content.add("ui/test/document.rml", TestDocument);
  content.add("ui/test/logic.lua", TestLogic);
  content.addToMod("ui/test/logic.lua", "function greet() ui.send('hijacked') end");
  auto ui = createUi(content.mount());
  REQUIRE(ui->loadDocument("test", idOf("ui/test/document")));
  CHECK_FALSE(ui->callScript("test", "greet", std::array<std::string, 1>{"lua"}));
  CHECK(commandNames(*ui).empty());
  CHECK(log.count(
            "the engine script ui/test/logic comes from the pack 'mod' (a mod, mods layer)") == 1);
  // Its own inline Lua and its event attributes still run.
  input::InputState input{input::defaultActionMap()};
  ui->show("test", true);
  frame(*ui, input);
  CHECK(click(*ui, input, "test", "second"));
  CHECK(commandNames(*ui) == std::vector<std::string>{"pressed"});
}

TEST_CASE("a mod's template taints every game document that uses it, also after the first") {
  const LogLines log;
  Content content;
  content.add("ui/tpl/frame.rml", FrameTemplate);
  content.add("ui/first/document.rml", FramedDocument);
  content.add("ui/second/document.rml", FramedDocument);
  content.addToMod("ui/tpl/frame.rml", ModFrameTemplate);
  auto ui = createUi(content.mount());
  REQUIRE(ui->loadDocument("first", idOf("ui/first/document")));
  REQUIRE(ui->loadDocument("second", idOf("ui/second/document")));
  input::InputState input{input::defaultActionMap()};
  for (const std::string_view name : {"first", "second"}) {
    CAPTURE(name);
    ui->show(name, true);
    frame(*ui, input);
    CHECK(click(*ui, input, name, "framed"));
    ui->hide(name);
  }
  // Neither the inline script nor the template's onclick ran, in either document.
  CHECK(commandNames(*ui).empty());
  CHECK(log.count("the document ui/tpl/frame comes from the pack 'mod' (a mod, mods layer)") == 2);
}

TEST_CASE("a mod's template named like the game's does not replace it in a game document") {
  Content content;
  content.add("ui/tpl/frame.rml", FrameTemplate);
  content.add("ui/first/document.rml", FramedDocument);
  content.add("ui/second/document.rml", FramedDocument);
  content.addToMod("ui/modtpl/frame.rml", ModFrameTemplate);
  content.addToMod("ui/modded/document.rml", R"rml(<rml>
<head><link type="text/template" href="/ui/modtpl/frame.rml"/></head>
<body template="frame"><p>mod</p></body>
</rml>)rml");
  auto ui = createUi(content.mount());
  // The game's template is read by the first document, then the mod's takes its name, then the
  // second document links the game's again.
  REQUIRE(ui->loadDocument("first", idOf("ui/first/document")));
  REQUIRE(ui->loadDocument("modded", idOf("ui/modded/document")));
  REQUIRE(ui->loadDocument("second", idOf("ui/second/document")));
  CHECK(commandNames(*ui) == std::vector<std::string>{"inline", "inline"});
  input::InputState input{input::defaultActionMap()};
  ui->show("second", true);
  frame(*ui, input);
  CHECK(click(*ui, input, "second", "framed"));
  CHECK(commandNames(*ui) == std::vector<std::string>{"game"});
}

TEST_CASE("a script cannot set an event attribute, so it cannot make Lua from text") {
  Content content;
  content.add("ui/test/document.rml", R"rml(<rml>
<head><script>
function on_show(document) shown = document end
function arm(name) shown:get("target"):set_attribute(name, "ui.send('armed')") end
function title() shown:get("target"):set_attribute("title", "fine") ui.send("titled") end
</script></head>
<body><button id="target">Target</button></body>
</rml>)rml");
  auto ui = createUi(content.mount());
  REQUIRE(ui->loadDocument("test", idOf("ui/test/document")));
  input::InputState input{input::defaultActionMap()};
  ui->show("test", true);
  frame(*ui, input);
  for (const std::string_view name : {"onclick", "OnClick", "onmousedown"}) {
    CAPTURE(name);
    CHECK_FALSE(ui->callScript("test", "arm", std::array<std::string, 1>{std::string{name}}));
  }
  REQUIRE(ui->callScript("test", "title"));
  CHECK(click(*ui, input, "test", "target"));
  CHECK(commandNames(*ui) == std::vector<std::string>{"titled"});
}

TEST_CASE("handlers a script causes share its instruction budget") {
  Content content;
  content.add("ui/loop/document.rml", R"rml(<rml><head><script>
local root
function on_show(document) root = document end
function click_forever() while true do root:get("button"):click() end end
function show_forever() while true do ui.show("other") ui.hide("other") end end
function fine() ui.send("fine") end
</script></head><body><button id="button" onclick="clicks = (clicks or 0) + 1">Go</button></body></rml>)rml");
  content.add(
      "ui/other/document.rml",
      "<rml><head><script>function on_show() shown = (shown or 0) + 1 end</script></head><body/></rml>");
  auto ui = createUi(content.mount(), nullptr, false,
                     script::ScriptLimits{.instructionsPerCall = 200'000});
  REQUIRE(ui->loadDocument("loop", idOf("ui/loop/document")));
  REQUIRE(ui->loadDocument("other", idOf("ui/other/document")));
  ui->show("loop");
  // Each click and each show runs a handler; were their budgets fresh, these loops would never end.
  CHECK_FALSE(ui->callScript("loop", "click_forever"));
  CHECK_FALSE(ui->callScript("loop", "show_forever"));
  // The next call has its own budget again.
  CHECK(ui->takeCommands().empty());
  REQUIRE(ui->callScript("loop", "fine"));
  CHECK(commandNames(*ui) == std::vector<std::string>{"fine"});
}

TEST_CASE("documents cannot change what other documents see") {
  Content content;
  content.add("ui/one/document.rml", R"rml(<rml><head><script>
string.upper = function() return "changed" end
math.pi = 3
ui.send = nil
_G.shared = true
local ok = pcall(function() getmetatable("").__index.lower = function() return "changed" end end)
</script></head><body/></rml>)rml");
  content.add("ui/two/document.rml", R"rml(<rml><head><script>
function tell()
	ui.send(string.upper("a") .. ("B"):lower() .. tostring(math.pi > 3.14) .. tostring(shared))
end
</script></head><body/></rml>)rml");
  auto ui = createUi(content.mount());
  REQUIRE(ui->loadDocument("one", idOf("ui/one/document")));
  REQUIRE(ui->loadDocument("two", idOf("ui/two/document")));
  REQUIRE(ui->callScript("two", "tell"));
  CHECK(commandNames(*ui) == std::vector<std::string>{"Abtruenil"});
}

TEST_CASE("scripts cannot flood the app with commands or text") {
  Content content;
  content.add("ui/flood/document.rml", R"rml(<rml><head><script>
function flood() for i = 1, 100000 do ui.send("again") end end
function long_name() ui.send(string.rep("n", 1000)) end
function long_text() ui.send("text", string.rep("t", 1000000)) end
</script></head><body><p id="label">label</p></body></rml>)rml");
  auto ui = createUi(content.mount());
  REQUIRE(ui->loadDocument("flood", idOf("ui/flood/document")));
  CHECK_FALSE(ui->callScript("flood", "flood"));
  const auto queued = ui->takeCommands();
  CHECK(queued.size() == 256);
  CHECK_FALSE(ui->callScript("flood", "long_name"));
  CHECK_FALSE(ui->callScript("flood", "long_text"));
  CHECK(ui->takeCommands().empty());
}

TEST_CASE("running out of script memory inside the API leaks nothing") {
  // Every API function that returns text or an element is called until Lua has no memory left for
  // the result. Lua unwinds with longjmp, so a C++ string alive at that moment would leak, and
  // LeakSanitizer would say so.
  Content content;
  content.add("ui/memory/document.rml", R"rml(<rml><head><script>
local root
local id = "label-with-a-long-id-that-does-not-fit-in-a-short-string"
function on_show(document) root = document end
local function exhaust(make)
	local kept = {}
	local ok = pcall(function() while true do kept[#kept + 1] = make() end end)
	kept = nil
	return ok
end
function fill()
	exhaust(function() return root:get(id):text() end)
	exhaust(function() return root:get(id):attribute("title") end)
	exhaust(function() return root:get(id).id end)
	exhaust(function() return root:get(id) end)
	exhaust(function() return ui.prompt("confirm") end)
	exhaust(function() return ui.setting("long") end)
	exhaust(function() return t(id) end)
	exhaust(function() return t("pause_menu.ui_scale.value", {percent = id}) end)
	exhaust(function() return ui.languages() end)
end
</script></head><body><p id="label-with-a-long-id-that-does-not-fit-in-a-short-string" title="a title long enough to live on the heap, not in the string">a text long enough to live on the heap, not inside the string</p></body></rml>)rml");
  auto ui = createUi(content.mount(), nullptr, false,
                     script::ScriptLimits{.memoryBytes = std::size_t{4} * 1024 * 1024,
                                          .instructionsPerCall = 1'000'000'000,
                                          .callDeadline = std::chrono::seconds{60}});
  REQUIRE(ui->loadDocument("memory", idOf("ui/memory/document")));
  ui->setSetting("long", std::string(200, 's'));
  ui->show("memory");
  CHECK(ui->callScript("memory", "fill"));
}

} // namespace dwe::ui::uitest
