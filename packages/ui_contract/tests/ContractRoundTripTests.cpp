#include <AssetId.hpp>
#include <RecordingBackend.hpp>
#include <RmlUiBackend.hpp>
#include <StandInBasePacks.hpp>
#include <Ui.hpp>
#include <UiCommand.hpp>
#include <UiDesc.hpp>
#include <UiTableBackend.hpp>

#include <doctest/doctest.h>

#include <memory>
#include <string>
#include <utility>
#include <variant>
#include <vector>

#include "ContractDesc.hpp"

namespace dwe::contract {
namespace {

// The same setting in and command out on every backend: the bird transport's speaker setting,
// read back by the backend and sent with its bird_action command.
constexpr std::string_view Speaker = "carrier";

void checkEcho(std::vector<ui::UiCommand> commands) {
  REQUIRE(commands.size() == 1);
  CHECK(commands.front().name == "bird_action");
  const auto* text = std::get_if<std::string>(&commands.front().value);
  REQUIRE(text != nullptr);
  CHECK(*text == Speaker);
}

TEST_CASE("the recording backend sends back a contract setting as a contract command") {
  const test_support::StandInBasePacks packs{DWE_GAME_PACK};
  auto made =
      ui::createUi(descOver(packs.files()), ui::tableBackend(&dwe_ui_backend_entry_recording));
  REQUIRE_MESSAGE(made.has_value(), made.error().message);
  ui::Ui& ui = **made;

  ui.setSetting("bird.speaker", std::string{Speaker});
  ui.update();
  REQUIRE(ui.callScript("bird_action", "echo", std::vector<std::string>{"bird.speaker"}));
  ui.update();
  checkEcho(ui.takeCommands());
}

TEST_CASE("the RmlUi backend sends back a contract setting as a contract command") {
  const test_support::StandInBasePacks packs{
      DWE_GAME_PACK,
      {{"ui/probe/document.rml",
        "<rml><head><script>function on_show(document) ui.send('bird_action', "
        "ui.setting('bird.speaker')) end</script></head><body/></rml>"}}};
  auto made = ui::createUi(descOver(packs.files()), ui::tableBackend(&dwe_ui_backend_entry_rmlui));
  REQUIRE_MESSAGE(made.has_value(), made.error().message);
  ui::Ui& ui = **made;

  ui.setSetting("bird.speaker", std::string{Speaker});
  const auto document = assets::AssetId::parse("ui/probe/document");
  REQUIRE(document.has_value());
  REQUIRE(ui.loadDocument("probe", *document));
  ui.show("probe");
  ui.update();
  checkEcho(ui.takeCommands());
}

TEST_CASE(
    "the RmlUi backend's documents read an option, send it back and read an unnamed setting") {
  const test_support::StandInBasePacks packs{
      DWE_GAME_PACK,
      {{"ui/probe/document.rml",
        "<rml><head><script>function on_show(document) ui.send('digital_time', "
        "not ui.setting('digital_time')) ui.send('bird_action', ui.setting('probe.unnamed')) "
        "end</script></head><body/></rml>"}}};
  auto made = ui::createUi(descOver(packs.files()), ui::tableBackend(&dwe_ui_backend_entry_rmlui));
  REQUIRE_MESSAGE(made.has_value(), made.error().message);
  ui::Ui& ui = **made;

  ui.setSetting("digital_time", false);
  ui.setSetting("probe.unnamed", std::string{Speaker});
  const auto document = assets::AssetId::parse("ui/probe/document");
  REQUIRE(document.has_value());
  REQUIRE(ui.loadDocument("probe", *document));
  ui.show("probe");
  ui.update();
  const std::vector<ui::UiCommand> sent = ui.takeCommands();
  REQUIRE(sent.size() == 2);
  CHECK(sent.front().name == "digital_time");
  CHECK(sent.front().value == ui::UiValue{true});
  CHECK(sent.back().value == ui::UiValue{std::string{Speaker}});
}

} // namespace
} // namespace dwe::contract
