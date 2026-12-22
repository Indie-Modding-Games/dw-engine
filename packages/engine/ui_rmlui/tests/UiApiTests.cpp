#include <ActionMap.hpp>
#include <AssetsImage.hpp>
#include <CoreLog.hpp>
#include <FileSystem.hpp>
#include <InputKeys.hpp>
#include <InputState.hpp>
#include <LocalizationCatalog.hpp>
#include <NativeUiContract.hpp>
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

// The packs with a document "hooked" that runs the given script, loaded hidden.
std::unique_ptr<Ui> hookedUi(Content& content, std::string_view script) {
  content.add("ui/hooked/document.rml",
              std::format("<rml><head><script>{}</script></head><body/></rml>", script));
  auto ui = createUi(content.mount());
  REQUIRE(ui->loadDocument("hooked", idOf("ui/hooked/document")));
  return ui;
}

} // namespace

TEST_CASE("a document tells the frames drawn from the ticks between them") {
  Content content;
  auto ui = hookedUi(content, "function ask() ui.send(tostring(math.floor(ui.frames()))) end");
  ui->update();
  REQUIRE(ui->callScript("hooked", "ask"));
  ui->update();
  ui->update();
  REQUIRE(ui->callScript("hooked", "ask"));
  CHECK(commandNames(*ui) == std::vector<std::string>{"1", "3"});
}

TEST_CASE("the UI API's adapters load before any document, only from the engine's own packs") {
  Content content;
  content.add("ui/api/zz_probe.lua", "probe = { answer = function() return 42 end }");
  content.addToMod("ui/api/zz_modded.lua", "modded = true");
  content.add("ui/asks/document.rml",
              "<rml><head><script>function ask() ui.send(tostring(probe.answer()) .. "
              "tostring(modded)) end</script></head><body/></rml>");
  auto ui = createUi(content.mount());
  REQUIRE(ui->loadDocument("asks", idOf("ui/asks/document")));
  REQUIRE(ui->callScript("asks", "ask"));
  CHECK(commandNames(*ui) == std::vector<std::string>{"42nil"});
}

TEST_CASE("a document's hooks get the events a setting fires, while they are on") {
  Content content;
  content.add("ui/api/zz_probe.lua", "event_source('probe.value', 'probe.changed')");
  auto ui = hookedUi(content, R"lua(
function got(event, document)
  ui.send("got", event.name .. "|" .. event.value .. "|" .. math.floor(event.version) .. "|"
    .. tostring(document ~= nil))
end
hooks.on("probe.changed", got)
hooks.on("probe.changed", got)
function stop() hooks.off("probe.changed", got) end
function flood()
  local failed = 0
  for _ = 1, 70 do
    if not pcall(hooks.on, "probe.flood", function() end) then failed = failed + 1 end
  end
  ui.send("failed", tostring(failed))
end
)lua");
  // A hidden document hears its events too, and a handler registered twice runs once.
  ui->setSetting("probe.value", std::string{"x"});
  auto commands = ui->takeCommands();
  REQUIRE(commands.size() == 1);
  CHECK(commands[0].name == "got");
  CHECK(commands[0].value == UiValue{std::string{"probe.value|x|1|true"}});
  // A setting no event comes from fires nothing.
  ui->setSetting("probe.other", std::string{"y"});
  CHECK(ui->takeCommands().empty());

  REQUIRE(ui->callScript("hooked", "stop"));
  ui->setSetting("probe.value", std::string{"z"});
  CHECK(ui->takeCommands().empty());

  // A document keeps at most 64 handlers: with none left, 64 of 70 register.
  REQUIRE(ui->callScript("hooked", "flood"));
  commands = ui->takeCommands();
  REQUIRE(commands.size() == 1);
  CHECK(commands[0].value == UiValue{std::string{"6"}});
}

TEST_CASE("an event declared with a value fires only when its setting changes to that value") {
  Content content;
  content.add("ui/api/zz_probe.lua", "event_source('probe.on', 'probe.started', true)\n"
                                     "event_source('probe.on', 'probe.ended', false)");
  auto ui = hookedUi(content, R"lua(
hooks.on("probe.started", function() ui.send("started") end)
hooks.on("probe.ended", function() ui.send("ended") end)
)lua");
  ui->setSetting("probe.on", true);
  CHECK(commandNames(*ui) == std::vector<std::string>{"started"});
  ui->setSetting("probe.on", false);
  CHECK(commandNames(*ui) == std::vector<std::string>{"ended"});
  // Another value fires neither.
  ui->setSetting("probe.on", std::string{"maybe"});
  CHECK(ui->takeCommands().empty());
}

TEST_CASE("the game fires a UI API event straight to the documents' hooks") {
  Content content;
  auto ui = hookedUi(content,
                     "hooks.on('probe.fired', function(event) ui.send('fired', event.item) end)");
  UiArguments table;
  table.emplace("item", UiValue{std::string{"key"}});
  CHECK(ui->fireEvent("probe.fired", table) == 1);
  const auto commands = ui->takeCommands();
  REQUIRE(commands.size() == 1);
  CHECK(commands[0].value == UiValue{std::string{"key"}});
  CHECK(ui->fireEvent("probe.unheard", table) == 0);
}

TEST_CASE("a document reports a state the game reads when it needs it, the latest value only") {
  Content content;
  content.add("ui/reporting/document.rml",
              "<rml><head><script>function on_show(document) "
              "ui.report('probe.portrait', true) ui.report('probe.medal', 3) "
              "ui.report('probe.medal', 4) end "
              "function on_hide(document) ui.report('probe.portrait', false) end"
              "</script></head><body/></rml>");
  auto ui = createUi(content.mount());
  REQUIRE(ui->loadDocument("reporting", idOf("ui/reporting/document")));
  CHECK(ui->reported("probe.portrait") == UiValue{});
  ui->show("reporting");
  CHECK(ui->reported("probe.portrait") == UiValue{true});
  CHECK(ui->reported("probe.medal") == UiValue{4.0});
  // A report is no command: the game's queue stays empty.
  CHECK(ui->takeCommands().empty());
  ui->hide("reporting");
  CHECK(ui->reported("probe.portrait") == UiValue{false});
}

TEST_CASE("the game asks for a screen and the active UI decides which document shows it") {
  Content content;
  content.add("ui/menu/document.rml", "<rml><head/><body id='body'>default</body></rml>");
  content.add("ui/addons/big/menu/document.rml", "<rml><head/><body id='body'>big</body></rml>");
  content.add("ui/caller/document.rml",
              "<rml><head><script>function on_show(document) ui.show('menu') end"
              "</script></head><body/></rml>");
  auto ui = createUi(content.mount());
  REQUIRE(ui->loadDocument("menu", idOf("ui/menu/document")));
  REQUIRE(ui->loadDocument("big.menu", idOf("ui/addons/big/menu/document")));
  REQUIRE(ui->loadDocument("caller", idOf("ui/caller/document")));
  // The default UI: the screen is the document of its name.
  CHECK(ui->screenDocument("menu") == "menu");
  ui->requestScreen("menu");
  CHECK(ui->isScreenOpen("menu"));
  CHECK(ui->elementText("menu", "body") == "default");
  ui->closeScreen("menu");
  // An addon's UI: the same screen shows its document, by the game's call and by a script's.
  ui->mapScreen("menu", "big.menu");
  CHECK(ui->screenDocument("menu") == "big.menu");
  ui->show("caller");
  CHECK(ui->isVisible("big.menu"));
  CHECK(ui->isScreenOpen("menu"));
  CHECK(ui->elementText("menu", "body") == "big");
  ui->closeScreen("menu");
  CHECK_FALSE(ui->isVisible("big.menu"));
  // The menu key opens the screen's document too.
  ui->setMenuDocument("menu");
  ui->requestScreen("menu", true);
  CHECK(ui->capturesInput());
  ui->closeScreen("menu");
  CHECK_FALSE(ui->capturesInput());
  ui->clearScreenMap();
  CHECK(ui->screenDocument("menu") == "menu");
}

namespace {

std::set<std::string> declaredApi() {
  std::set<std::string> declared;
  for (const UiContractEntry& entry : nativeUiContract()) {
    CHECK(entry.kind == UiContractKind::Function);
    declared.emplace(entry.name);
  }
  return declared;
}

// What a shown document's environment holds: the ui table, hooks, t and document_name.
void addEnvironmentNames(std::set<std::string>& bound) {
  Content content;
  content.add("ui/names/document.rml",
              "<rml><head><script>function on_show() local names = {} "
              "for name in pairs(ui) do names[#names + 1] = 'ui.' .. name end "
              "for name in pairs(hooks) do names[#names + 1] = 'hooks.' .. name end "
              "if type(t) == 'function' then names[#names + 1] = 't' end "
              "if type(document_name) == 'string' then names[#names + 1] = 'document_name' end "
              "ui.send('names', table.concat(names, ' ')) end</script></head><body/></rml>");
  auto ui = createUi(content.mount());
  REQUIRE(ui->loadDocument("names", idOf("ui/names/document")));
  ui->show("names");
  const auto commands = ui->takeCommands();
  REQUIRE(commands.size() == 1);
  const auto* names = std::get_if<std::string>(&commands[0].value);
  REQUIRE(names != nullptr);
  for (const auto part : std::views::split(*names, ' ')) {
    bound.emplace(std::string_view{part});
  }
}

std::string readUiSource(const std::filesystem::path& relative) {
  std::ifstream stream{std::filesystem::path{DWE_UI_SOURCE_DIR} / relative, std::ios::binary};
  REQUIRE(stream.good());
  return std::string{std::istreambuf_iterator<char>{stream}, std::istreambuf_iterator<char>{}};
}

// The methods and properties one source binds, each usertype's up to the next one; returns how
// many usertypes it binds.
std::size_t addUsertypeMembers(const std::string& source, std::set<std::string>& bound) {
  const std::regex usertype{R"re(new_usertype<\w+>\(\s*"(\w+)")re"};
  const std::regex member{
      R"re((?:,|\n)[ \t]*"([a-z_]+)",\s*(?:sol::(readonly_property)?|[\[&\w]))re"};
  std::vector<std::pair<std::size_t, std::string>> found;
  for (std::sregex_iterator type{source.begin(), source.end(), usertype};
       type != std::sregex_iterator{}; ++type) {
    found.emplace_back(static_cast<std::size_t>(type->position()), (*type)[1].str());
  }
  for (std::size_t type = 0; type < found.size(); ++type) {
    const std::size_t from = found[type].first;
    const std::size_t to = type + 1 < found.size() ? found[type + 1].first : source.size();
    const std::string body = source.substr(from, to - from);
    for (std::sregex_iterator name{body.begin(), body.end(), member};
         name != std::sregex_iterator{}; ++name) {
      const char* separator = (*name)[2].matched ? "." : ":";
      bound.emplace(std::format("{}{}{}", found[type].second, separator, (*name)[1].str()));
    }
  }
  return found.size();
}

// The methods and properties of elements and events: the usertypes the files of scripting/ bind.
void addElementAndEventMembers(std::set<std::string>& bound) {
  std::size_t types = 0;
  for (const auto& entry : std::filesystem::directory_iterator{
           std::filesystem::path{DWE_UI_SOURCE_DIR} / "scripting"}) {
    if (entry.path().extension() == ".cpp") {
      types += addUsertypeMembers(readUiSource("scripting" / entry.path().filename()), bound);
    }
  }
  REQUIRE(types == 2);
}

// The handlers the UI calls: every source but the contract's own.
void addCalledHandlers(std::set<std::string>& bound) {
  const std::regex handler{R"re("(on_[a-z_]+)")re"};
  const std::filesystem::path root{DWE_UI_SOURCE_DIR};
  for (const auto& entry : std::filesystem::recursive_directory_iterator{root}) {
    const std::filesystem::path relative = entry.path().lexically_relative(root);
    const bool code = entry.path().extension() == ".cpp" || entry.path().extension() == ".hpp";
    if (!code || relative == "contract/NativeUiContract.cpp") {
      continue;
    }
    const std::string source = readUiSource(relative);
    for (std::sregex_iterator found{source.begin(), source.end(), handler};
         found != std::sregex_iterator{}; ++found) {
      bound.emplace((*found)[1].str());
    }
  }
}

} // namespace

TEST_CASE("the engine's Lua API is the one its contract declares, no more and no less") {
  const std::set<std::string> declared = declaredApi();
  std::set<std::string> bound;
  addEnvironmentNames(bound);
  addElementAndEventMembers(bound);
  addCalledHandlers(bound);
  for (const std::string& name : bound) {
    CHECK_MESSAGE(declared.contains(name),
                  std::format("{} exists but nativeUiContract() does not declare it", name));
  }
  for (const std::string& name : declared) {
    CHECK_MESSAGE(bound.contains(name),
                  std::format("nativeUiContract() declares {}, which does not exist", name));
  }
}

} // namespace dwe::ui::uitest
