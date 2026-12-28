#include <ActionMap.hpp>
#include <AssetsImage.hpp>
#include <CoreLog.hpp>
#include <DpScale.hpp>
#include <FileSystem.hpp>
#include <InputKeys.hpp>
#include <InputState.hpp>
#include <LocalizationCatalog.hpp>
#include <RmlUiBackend.hpp>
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

TEST_CASE("documents load through the virtual file system and run their scripts") {
  Content content;
  auto ui = testDocumentUi(content);

  CHECK_FALSE(ui->isVisible("test"));
  CHECK(ui->elementText("test", "label") == "before");
  ui->show("test");
  CHECK(ui->isVisible("test"));
  // Text set from Lua is text, never markup.
  CHECK(ui->elementText("test", "label") == "shown 1 &lt;&amp;&gt;");
  CHECK_FALSE(ui->capturesInput());

  REQUIRE(ui->callScript("test", "greet", std::array<std::string, 1>{"lua"}));
  const auto commands = ui->takeCommands();
  REQUIRE(commands.size() == 1);
  CHECK(commands[0].name == "greeted");
  CHECK(commands[0].value == UiValue{std::string{"lua"}});
  CHECK_FALSE(ui->callScript("test", "missing"));

  CHECK_FALSE(ui->loadDocument("nothing", idOf("ui/test/missing")));
}

TEST_CASE("a runtime image the game has not bound loads as an empty one, without a warning") {
  Content content;
  content.add("ui/test/document.rml", R"rml(<rml>
<head><link type="text/rcss" href="/ui/common/base.rcss"/></head>
<body><img id="portrait" src="/runtime/portrait"/></body>
</rml>)rml");
  auto ui = createUi(content.mount());
  const LogLines log;
  REQUIRE(ui->loadDocument("test", idOf("ui/test/document")));
  ui->show("test");
  ui->update();
  CHECK(log.count("runtime/portrait") == 0);
}

TEST_CASE("there is one UI at a time, and it needs files") {
  Content content;
  auto& files = content.mount();
  CHECK_FALSE(ui::createUi(UiDesc{}, RmlUiBackend::entry()).has_value());
  auto ui = createUi(files);
  CHECK_FALSE(
      ui::createUi(
          UiDesc{.files = &files, .clock = {}, .cursor = {}, .engineCode = fixture::engineCode()},
          RmlUiBackend::entry())
          .has_value());
  ui.reset();
  auto again = ui::createUi(
      UiDesc{.files = &files, .clock = {}, .cursor = {}, .engineCode = fixture::engineCode()},
      RmlUiBackend::entry());
  CHECK(again.has_value());
}

TEST_CASE("each document has its own Lua environment") {
  Content content;
  content.add("ui/one/document.rml",
              "<rml><head><script>value = 'one'\nfunction tell() ui.send(value) end"
              "</script></head><body/></rml>");
  content.add("ui/two/document.rml",
              "<rml><head><script>value = 'two'\nfunction tell() ui.send(value) end"
              "</script></head><body/></rml>");
  auto ui = createUi(content.mount());
  loadDocuments(*ui, {"one", "two"});
  REQUIRE(ui->callScript("two", "tell"));
  REQUIRE(ui->callScript("one", "tell"));
  CHECK(commandNames(*ui) == std::vector<std::string>{"two", "one"});
}

TEST_CASE("a broken script is reported and the document still loads") {
  Content content;
  content.add("ui/broken/document.rml",
              "<rml><head><script>this is not lua</script><script>while true do end</script></head>"
              "<body><p id='text' onclick='error(1)'>still here</p></body></rml>");
  auto ui = createUi(content.mount());
  REQUIRE(ui->loadDocument("broken", idOf("ui/broken/document")));
  CHECK(ui->elementText("broken", "text") == "still here");
}

TEST_CASE("hot reload picks up an edited document") {
  Content content;
  FakeClock clock;
  auto ui = testDocumentUi(content, &clock);
  ui->show("test");
  CHECK(ui->elementText("test", "label") == "shown 1 &lt;&amp;&gt;");

  content.add("ui/test/logic.lua",
              R"(function on_show(document) document:get("label"):set_text("edited") end)");
  ui->reloadChanged();
  CHECK(ui->elementText("test", "label") ==
        "shown 1 &lt;&amp;&gt;"); // checked at most twice a second
  clock.now = 1.0;
  ui->reloadChanged();
  CHECK(ui->isVisible("test"));
  CHECK(ui->elementText("test", "label") == "edited");
}

TEST_CASE("the UI scale is clamped, and the UI follows high-density displays") {
  Content content;
  auto ui = testDocumentUi(content);
  ui->show("test");
  ui->update();
  CHECK(ui->dpRatio() == doctest::Approx(1.0F));
  const auto small = ui->elementCenter("test", "second");
  REQUIRE(small.has_value());

  // The same window on a display with twice the pixels: the button stays in the middle and grows.
  ui->resize(2560, 1440);
  ui->update();
  const float ratio = dpRatioFor(2560, 1440, 1.0F, menuFit());
  CHECK(ui->dpRatio() == doctest::Approx(ratio));
  const auto large = ui->elementCenter("test", "second");
  REQUIRE(large.has_value());
  CHECK(large.value_or(Ui::Point{}).x ==
        doctest::Approx(small.value_or(Ui::Point{}).x * 2.0F).epsilon(0.01));
  CHECK(large.value_or(Ui::Point{}).y ==
        doctest::Approx(small.value_or(Ui::Point{}).y * ratio).epsilon(0.01));

  ui->setScale(1.5F);
  CHECK(ui->dpRatio() == doctest::Approx(ratio * 1.5F));
  ui->setScale(100.0F);
  CHECK(ui->scale() == doctest::Approx(Ui::MaxScale));
  ui->setScale(0.01F);
  CHECK(ui->scale() == doctest::Approx(Ui::MinScale));
  ui->setScale(std::numeric_limits<float>::quiet_NaN());
  CHECK(ui->scale() == doctest::Approx(Ui::MinScale));
  ui->setScale(std::numeric_limits<float>::infinity());
  CHECK(ui->scale() == doctest::Approx(Ui::MinScale));
  CHECK(std::isfinite(ui->dpRatio()));
}

TEST_CASE("a screen drawn for the whole window keeps the design's size while it shows") {
  Content content;
  addTestDocument(content);
  content.add("ui/table/document.rml",
              "<rml><head><link type='text/rcss' href='/ui/common/base.rcss'/></head>"
              "<body data-ui-fit='window'><div id='cloth'/></body></rml>");
  auto ui = createUi(content.mount());
  loadDocuments(*ui, {"test", "table"});
  ui->resize(1920, 1080);
  ui->show("test");
  ui->update();
  CHECK(ui->dpRatio() == doctest::Approx(dpRatioFor(1920, 1080, 1.0F, menuFit())));
  ui->show("table");
  ui->update();
  CHECK(ui->dpRatio() == doctest::Approx(1.5F));
  ui->hide("table");
  ui->update();
  CHECK(ui->dpRatio() == doctest::Approx(dpRatioFor(1920, 1080, 1.0F, menuFit())));
}

TEST_CASE("hot reload keeps the old document when the edit is broken, and keeps its place") {
  Content content;
  addTestDocument(content);
  content.add("ui/top/document.rml",
              "<rml><head><link type='text/rcss' href='/ui/common/base.rcss'/></head>"
              "<body><button id='top' autofocus='autofocus'>Top</button></body></rml>");
  FakeClock clock;
  auto ui = createUi(content.mount(), &clock, true);
  loadDocuments(*ui, {"test", "top"});
  ui->show("test", true);
  ui->show("top", true);
  CHECK(ui->focusedElementId("top") == "top");

  content.add("ui/test/document.rml", "<rml><body><p id='label'>edited</p></body></rml>");
  clock.now = 1.0;
  ui->reloadChanged();
  CHECK(ui->elementText("test", "label") == "edited");
  // The reloaded document stayed under the one shown after it.
  CHECK(ui->focusedElementId("top") == "top");
  CHECK(ui->isVisible("test"));

  // An editor that saves by replacing the file leaves it missing for a moment.
  content.memory.removeFile("packs/tests/ui/test/document.rml");
  clock.now = 2.0;
  ui->reloadChanged();
  CHECK(ui->isVisible("test"));
  CHECK(ui->elementText("test", "label") == "edited");
}

TEST_CASE("a path names an asset only with the extension of the file that provides it") {
  Content content;
  content.add("ui/test/document.rml", "<rml><head><script src='logic.lua'/></head><body/></rml>");
  // The script is not there: a text file with its name is, and is not run as one.
  content.add("ui/test/logic.txt", "ui.send('ran')");
  auto ui = createUi(content.mount());
  REQUIRE(ui->loadDocument("test", idOf("ui/test/document")));
  CHECK(ui->takeCommands().empty());
}

} // namespace dwe::ui::uitest
