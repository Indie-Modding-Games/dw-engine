// The example addons (packages/content/examples/ui-addons/, apps/docs/modding/ui-addons.md): each
// one reads, suits this UI API, uses only names the UI contract declares and texts the game has,
// and goes on in the game's UI without a script error, as a player who copies its folder, or a .zip
// of it, would see it.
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
#include "UiContractFiles.hpp"
#include "core/skins/UiAddonSetting.hpp"

namespace dwe::app::ui_addon_examples {

Problems::Problems() {
  static const bool added = [] {
    core::addLogSink([](core::LogLevel level, std::string_view message) {
      if (level == core::LogLevel::Warning || level == core::LogLevel::Error) {
        lines().emplace_back(message);
      }
    });
    return true;
  }();
  static_cast<void>(added);
  clear();
}

void Problems::clear() {
  lines().clear();
}

std::string Problems::joined() {
  std::string text;
  for (const std::string& line : lines()) {
    text += line + "\n";
  }
  return text;
}

std::vector<std::string>& Problems::lines() {
  static std::vector<std::string> written;
  return written;
}

} // namespace dwe::app::ui_addon_examples

namespace dwe::app {
namespace {

using ui_addon_examples::Copied;
using ui_addon_examples::examples;
using ui_addon_examples::Installed;
using ui_addon_examples::Problems;
using ui_addon_examples::readExample;
using ui_contract_files::readText;

} // namespace

TEST_CASE("there are example addons: a whole UI and a plugin") {
  bool whole = false;
  bool plugin = false;
  for (const std::filesystem::path& example : examples()) {
    const Installed installed{example};
    const ui::UiAddon addon = readExample(installed, example);
    whole = whole || addon.type == ui::UiAddonType::Ui;
    plugin = plugin || addon.type == ui::UiAddonType::Plugin;
  }
  CHECK(whole);
  CHECK(plugin);
}

TEST_CASE("every example addon reads, suits this UI API and uses only what the contract declares") {
  const std::regex call{R"(ui\.(setting|send|report)\(\s*["']([^"']+)["']\s*[,)])"};
  const std::regex api{
      R"(\b(partner|clock|bag|player|field|options|battle|versus|story|dialog|naming)\.([a-z_]+)\()"};
  const std::regex text{R"(\bt\(\s*["']([^"']+)["'])"};
  for (const std::filesystem::path& example : examples()) {
    CAPTURE(example.filename().string());
    const Installed installed{example};
    const ui::UiAddon addon = readExample(installed, example);
    CHECK(addon.uiApi.contains(ui::CurrentUiApiVersion));
    auto english = localization::Catalog::load(*installed.files, "en");
    REQUIRE(english.has_value());
    for (const auto& entry : std::filesystem::recursive_directory_iterator{example}) {
      if (!entry.is_regular_file() || entry.path().extension() != ".lua") {
        continue;
      }
      const std::string source = readText(entry.path());
      const std::string file = entry.path().filename().string();
      for (std::sregex_iterator found{source.begin(), source.end(), call};
           found != std::sregex_iterator{}; ++found) {
        const std::string kind = (*found)[1].str();
        const std::string name = (*found)[2].str();
        if (kind == "send") {
          CHECK_MESSAGE(addonMaySend(name),
                        std::format("{} sends {}, which no addon may", file, name));
        } else {
          const bool declared =
              contract::declaresName(ui::UiContractKind::Option, name) ||
              contract::declaresName(kind == "setting" ? ui::UiContractKind::Setting
                                                       : ui::UiContractKind::Report,
                                     name);
          CHECK_MESSAGE(declared, std::format("{} uses ui.{}(\"{}\"), which the contract lacks",
                                              file, kind, name));
        }
      }
      for (std::sregex_iterator found{source.begin(), source.end(), api};
           found != std::sregex_iterator{}; ++found) {
        const std::string name = (*found)[1].str() + "." + (*found)[2].str();
        const bool declared = contract::declaresName(ui::UiContractKind::Query, name) ||
                              contract::declaresName(ui::UiContractKind::Action, name);
        CHECK_MESSAGE(declared, std::format("{} calls {}, which the contract lacks", file, name));
      }
      for (std::sregex_iterator found{source.begin(), source.end(), text};
           found != std::sregex_iterator{}; ++found) {
        const std::string key = (*found)[1].str();
        CHECK_MESSAGE(installed.texts->find(key).has_value(),
                      std::format("{} shows {}, which the Spanish texts lack", file, key));
        CHECK_MESSAGE(english->find(key).has_value(),
                      std::format("{} shows {}, which the English texts lack", file, key));
      }
    }
  }
}

namespace {

// Puts an installed example on over the game's UI, as the game does, and checks it goes on without
// a script error and sends only what an addon may.
void goesOn(const Installed& installed, const std::filesystem::path& example) {
  const Problems problems;
  const ui::UiAddon addon = readExample(installed, example);
  auto ui = installed.createUi();
  ui->setAddonCommandFilter(
      [&ui](std::string_view command) { return addonMaySend(command, battleWindowsOf(*ui)); });
  // The game's documents of the screens a whole UI covers, as the game loads them.
  auto game = ui::readUiAddon(*installed.files, ui::DefaultUiFolder);
  REQUIRE(game.has_value());
  for (const auto& [screen, document] : addon.screens) {
    const auto found = game->screens.find(screen);
    REQUIRE_MESSAGE(found != game->screens.end(), screen);
    REQUIRE(ui->loadDocument(screen, found->second));
  }
  // The clock running, as in the field.
  ui->setSetting("hud.shown", true);
  ui->setSetting("hud.clock.hour", 7.0);
  ui->setSetting("hud.clock.minute", 5.0);
  ui->setSetting("hud.clock.day", 3.0);
  Problems::clear();
  if (addon.type == ui::UiAddonType::Ui) {
    REQUIRE_MESSAGE(ui->useUiAddon(addon).has_value(), Problems::joined());
    for (const auto& [screen, document] : addon.screens) {
      ui->requestScreen(screen);
      CHECK(ui->isScreenOpen(screen));
      CHECK(ui->screenDocument(screen) == std::format("{}.{}", addon.id, screen));
    }
  } else {
    REQUIRE_MESSAGE(ui->addUiPlugin(addon).has_value(), Problems::joined());
    CHECK(ui->uiPlugins() == std::vector<std::string>{addon.id});
  }
  ui->update();
  // A battle starts and its fight runs: two fighters and their HP.
  ui->setSetting("battle.fighter.count", 2.0);
  ui->setSetting("battle.fighter.0.hp", 80.0);
  ui->setSetting("battle.fighter.0.max_hp", 100.0);
  ui->setSetting("battle.fighter.1.hp", 40.0);
  ui->setSetting("battle.fighter.1.max_hp", 120.0);
  ui->setSetting("battle.phase", std::string{"fight"});
  ui->setSetting("battle.active", true);
  ui->setSetting("battle.revision", 1.0);
  ui->update();
  ui->setSetting("battle.phase", std::string{"end"});
  ui->setSetting("battle.active", false);
  ui->update();
  CHECK_MESSAGE(Problems::joined().empty(), Problems::joined());
  // It takes nothing from the game it may not.
  for (const ui::UiCommand& command : ui->takeCommands()) {
    CHECK(addonMaySend(command.name));
  }
}

} // namespace

TEST_CASE("every example addon goes on over the game's UI without a script error") {
  for (const std::filesystem::path& example : examples()) {
    CAPTURE(example.filename().string());
    goesOn(Installed{example}, example);
  }
}

TEST_CASE("every example addon zipped reads and goes on the same as its folder") {
  for (const std::filesystem::path& example : examples()) {
    CAPTURE(example.filename().string());
    const ui::UiAddon folder = readExample(Installed{example}, example);
    for (const Copied copied : {Copied::ZipRoot, Copied::ZipFolder}) {
      CAPTURE(static_cast<int>(copied));
      const Installed installed{example, copied};
      const ui::UiAddon zipped = readExample(installed, example);
      CHECK(zipped.id == folder.id);
      CHECK(zipped.name == folder.name);
      CHECK(zipped.folder == folder.folder);
      CHECK(zipped.screens == folder.screens);
      CHECK(zipped.documents == folder.documents);
      goesOn(installed, example);
    }
  }
}

} // namespace dwe::app
