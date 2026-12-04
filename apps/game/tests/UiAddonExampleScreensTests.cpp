// The example addons on the game's screens (apps/docs/modding/ui-addons.md): the battle's HP and
// the story log examples, and what an addon may send (the story, dialog and naming actions, the
// developer menu).
#include <CommandId.hpp>
#include <OptionId.hpp>
#include <UiContract.hpp>
#include <dwe/assets/asset_id.hpp>
#include <dwe/assets/file_system.hpp>
#include <dwe/assets/virtual_file_system.hpp>
#include <dwe/content/user_ui_addons.hpp>
#include <dwe/core/log.hpp>
#include <dwe/localization/catalog.hpp>
#include <dwe/test_support/temp_folder.hpp>
#include <dwe/test_support/zip_writer.hpp>
#include <dwe/ui/ui.hpp>
#include <dwe/ui/ui_addon.hpp>
#include <dwe/ui/ui_contract.hpp>

#include <doctest/doctest.h>

#include <algorithm>
#include <array>
#include <cstdint>
#include <filesystem>
#include <format>
#include <fstream>
#include <iterator>
#include <memory>
#include <regex>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "UiAddonExamples.hpp"
#include "core/skins/UiAddonSetting.hpp"

namespace dwe::app {
namespace {

using contract::CommandId;
using contract::commandIdOf;
using contract::commandName;
using contract::OptionId;
using contract::optionName;
using ui_addon_examples::examples;
using ui_addon_examples::Installed;
using ui_addon_examples::Problems;
using ui_addon_examples::readExample;
using ui_addon_examples::writeProbePlugin;
using ui_contract_files::readText;

} // namespace

TEST_CASE("the battle example shows every fighter's HP while a fight runs, and nothing after it") {
  const std::filesystem::path example = std::filesystem::path{DWE_UI_EXAMPLES_DIR} / "battle_hp";
  const Installed installed{example};
  const ui::UiAddon addon = readExample(installed, example);
  auto ui = installed.createUi();
  REQUIRE(ui->addUiPlugin(addon).has_value());
  const std::string document = "battle_hp.document";
  CHECK(ui->elementHasClass(document, "panel", "hidden"));
  ui->setSetting("battle.fighter.count", 2.0);
  ui->setSetting("battle.fighter.0.hp", 80.0);
  ui->setSetting("battle.fighter.0.max_hp", 100.0);
  ui->setSetting("battle.fighter.1.hp", 40.0);
  ui->setSetting("battle.fighter.1.max_hp", 160.0);
  ui->setSetting("battle.phase", std::string{"fight"});
  ui->setSetting("battle.active", true);
  ui->update();
  CHECK_FALSE(ui->elementHasClass(document, "panel", "hidden"));
  CHECK(ui->elementText(document, "hp-1") == "PV 80");
  CHECK(ui->elementText(document, "hp-2") == "PV 40");
  CHECK(ui->styleProperty(document, "fill-2", "width") == "25%");
  CHECK(ui->elementHasClass(document, "row-3", "hidden"));
  // It steps aside while the bag is open over the fight.
  ui->setSetting("battle.bag.open", true);
  ui->setSetting("battle.revision", 1.0);
  ui->update();
  CHECK(ui->elementHasClass(document, "panel", "hidden"));
  ui->setSetting("battle.bag.open", false);
  ui->setSetting("battle.revision", 2.0);
  ui->update();
  CHECK_FALSE(ui->elementHasClass(document, "panel", "hidden"));
  // A hit: the battle's revision redraws it.
  ui->setSetting("battle.fighter.1.hp", 0.0);
  ui->setSetting("battle.revision", 3.0);
  ui->update();
  CHECK(ui->elementText(document, "hp-2") == "PV 0");
  ui->setSetting("battle.active", false);
  ui->update();
  CHECK(ui->elementHasClass(document, "panel", "hidden"));
}

TEST_CASE("the story log example keeps the last pages said, with their speakers") {
  const Problems problems;
  const std::filesystem::path example = std::filesystem::path{DWE_UI_EXAMPLES_DIR} / "story_log";
  const Installed installed{example};
  const ui::UiAddon addon = readExample(installed, example);
  auto ui = installed.createUi();
  ui->setAddonCommandFilter([](std::string_view command) { return addonMaySend(command); });
  Problems::clear();
  REQUIRE_MESSAGE(ui->addUiPlugin(addon).has_value(), Problems::joined());
  const std::string log = addon.id + ".document";
  // The story's box shows two pages, one said by a character and one by nobody.
  const auto page = [&](double number, std::string_view speaker, std::string_view text) {
    const bool named = !speaker.empty();
    ui->setSetting("story_textbox.open", true);
    ui->setSetting("story_textbox.row_count", named ? 2.0 : 1.0);
    ui->setSetting("story_textbox.speaker", std::string{speaker});
    ui->setSetting("story_textbox.speaker_kind", std::string{named ? "character" : "none"});
    const std::string first = named ? std::string{speaker} : std::string{text};
    ui->setSetting("story_textbox.row.0.runs", 1.0);
    ui->setSetting("story_textbox.row.0.run.0.text", first);
    ui->setSetting("story_textbox.row.1.runs", 1.0);
    ui->setSetting("story_textbox.row.1.run.0.text", std::string{text});
    ui->setSetting("story_textbox.revision", number);
    ui->setSetting("story_textbox.page", number);
    ui->update();
  };
  page(1.0, "Host", "Welcome.");
  page(2.0, "", "A sign.");
  CHECK_FALSE(ui->elementHasClass(log, "log", "hidden"));
  CHECK(ui->elementText(log, "speaker-1") == "Host");
  CHECK(ui->elementText(log, "text-1") == "Welcome.");
  CHECK(ui->elementHasClass(log, "speaker-2", "hidden"));
  CHECK(ui->elementText(log, "text-2") == "A sign.");
  CHECK(ui->elementHasClass(log, "line-3", "hidden"));
  // The box closes: the log hides with it.
  ui->setSetting("story_textbox.open", false);
  ui->setSetting("story_textbox.revision", 3.0);
  ui->update();
  CHECK(ui->elementHasClass(log, "log", "hidden"));
  CHECK_MESSAGE(Problems::joined().empty(), Problems::joined());
  CHECK(ui->takeCommands().empty());
}

TEST_CASE("an addon's call of a story, dialog or naming action sends only what the game takes") {
  // A plugin that asks each box through its namespace's action, while the boxes wait for it.
  const test_support::TempFolder folder;
  const std::filesystem::path probe = writeProbePlugin(
      folder.path(), "api_probe", R"(<p id="story"></p><p id="dialog"></p><p id="naming"></p>)",
      R"(local function try(call)
  local ok, problem = pcall(call)
  return ok and "sent" or tostring(problem)
end
function on_show(document)
  document:get("story"):set_text(try(story.advance))
  document:get("dialog"):set_text(try(dialog.cancel))
  document:get("naming"):set_text(try(naming.erase))
end
)");
  const Installed installed{probe};
  const ui::UiAddon addon = readExample(installed, probe);
  auto ui = installed.createUi();
  // The game would take these three now; this filter takes none of them from an addon.
  ui->setAddonCommandFilter([](std::string_view command) {
    const auto id = commandIdOf(command);
    return addonMaySend(command) && id != CommandId::StoryAdvance &&
           id != CommandId::DialogAnswer && id != CommandId::NamingErase;
  });
  auto game = ui::readUiAddon(*installed.files, ui::DefaultUiFolder);
  REQUIRE(game.has_value());
  for (const std::string_view screen : {"dialog", "naming_box"}) {
    const auto found = game->screens.find(std::string{screen});
    REQUIRE_MESSAGE(found != game->screens.end(), screen);
    REQUIRE(ui->loadDocument(screen, found->second));
    ui->show(screen);
  }
  ui->setSetting("story_textbox.input", std::string{"page"});
  ui->update();
  (void)ui->takeCommands();
  REQUIRE(ui->addUiPlugin(addon).has_value());
  ui->update();
  const std::string document = addon.id + ".document";
  CHECK(ui->elementText(document, "story").contains("an addon may not send story_advance"));
  CHECK(ui->elementText(document, "dialog").contains("an addon may not send dialog_answer"));
  CHECK(ui->elementText(document, "naming").contains("an addon may not send naming_erase"));
  CHECK(ui->takeCommands().empty());
}

TEST_CASE("an addon may not reach the developer menu, while the game's own documents still can") {
  const test_support::TempFolder folder;
  const std::array names{commandName(CommandId::OpenDevMenu), commandName(CommandId::DevMenuRun),
                         commandName(CommandId::DevMenuClose), optionName(OptionId::DevTools),
                         optionName(OptionId::FreeExploration)};
  std::string body;
  std::string sends;
  for (const std::string_view name : names) {
    CAPTURE(name);
    CHECK((contract::declaresName(ui::UiContractKind::Command, name) ||
           contract::declaresName(ui::UiContractKind::Option, name)));
    CHECK_FALSE(addonMaySend(name));
    body += std::format("<p id=\"{}\"></p>", name);
    sends += std::format("  document:get(\"{0}\"):set_text(try(\"{0}\"))\n", name);
  }
  const std::filesystem::path probe = writeProbePlugin(folder.path(), "dev_probe", body,
                                                       std::format(R"(local function try(name)
  local ok, problem = pcall(ui.send, name, true)
  return ok and "sent" or tostring(problem)
end
function on_show(document)
{}end
)",
                                                                   sends));
  Installed installed{probe};
  const ui::UiAddon addon = readExample(installed, probe);
  const auto filtered = [&installed] {
    auto ui = installed.createUi();
    ui->setAddonCommandFilter([](std::string_view command) { return addonMaySend(command); });
    return ui;
  };

  auto asAddon = filtered();
  REQUIRE(asAddon->addUiPlugin(addon).has_value());
  asAddon->update();
  const std::string document = addon.id + ".document";
  for (const std::string_view name : names) {
    CAPTURE(name);
    CHECK(asAddon->elementText(document, name)
              .contains(std::format("an addon may not send {}", name)));
  }
  CHECK(asAddon->takeCommands().empty());
  asAddon.reset();

  // The same document in the game's own pack sends every one of them.
  for (const char* file : {"document.rml", "logic.lua"}) {
    installed.memory.addFile(std::filesystem::path{"packs/game/ui/dev_probe"} / file,
                             readText(probe / file));
  }
  REQUIRE(installed.files->rescan());
  const auto own = assets::AssetId::parse("ui/dev_probe/document");
  REQUIRE(own.has_value());
  auto asGame = filtered();
  REQUIRE(asGame->loadDocument("dev_probe", *own));
  asGame->show("dev_probe");
  asGame->update();
  std::vector<std::string> sent;
  for (const ui::UiCommand& command : asGame->takeCommands()) {
    sent.push_back(command.name);
  }
  for (const std::string_view name : names) {
    CAPTURE(name);
    CHECK(asGame->elementText("dev_probe", name) == "sent");
    CHECK(std::ranges::contains(sent, name));
  }
}

} // namespace dwe::app
