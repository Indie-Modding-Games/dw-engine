#include <CoreYaml.hpp>
#include <YamlReader.hpp>

#include <filesystem>
#include <format>
#include <string>
#include <utility>

#include "autotest/AutotestRoute.hpp"
#include "autotest/StepParser.hpp"
#include "device_names.hpp"
#include "options.hpp"

namespace dwe::app {
namespace {

using assets::YamlReader;
using core::YamlNode;

// A start option that only goes with another: `needs` names the other, false here.
void readStartFlag(YamlReader& reader, const YamlNode& route, std::string_view key, bool& flag,
                   bool allowed, std::string_view needs) {
  if (const YamlNode* node = route.find(key)) {
    flag = reader.boolean(*node);
    if (flag && !allowed) {
      reader.fail(*node, std::format("{} needs {}: true", key, needs));
    }
  }
}

void readScreens(YamlReader& reader, const YamlNode& route, AutotestStart& start) {
  if (const YamlNode* mainMenu = route.find("main_menu")) {
    start.mainMenu = reader.boolean(*mainMenu);
  }
  readStartFlag(reader, route, "boot_screen", start.bootScreen, start.mainMenu, "main_menu");
  readStartFlag(reader, route, "language_first", start.languageFirst, start.bootScreen,
                "boot_screen");
  readStartFlag(reader, route, "skin_first", start.skinFirst, start.bootScreen, "boot_screen");
  readStartFlag(reader, route, "new_game_rules", start.newGameRules, start.mainMenu, "main_menu");
  readStartFlag(reader, route, "new_game_randomizer", start.newGameRandomizer, start.newGameRules,
                "new_game_rules");
  readStartFlag(reader, route, "new_game_scene", start.newGameScene, start.mainMenu, "main_menu");
}

void readNames(YamlReader& reader, const YamlNode& names, AutotestStart& start) {
  if (!reader.expectKeys(names, "names", {}, {"player", "partner"})) {
    return;
  }
  session::NewGameChoice choice;
  if (const YamlNode* player = names.find("player")) {
    choice.tamerName = reader.text(*player);
  }
  if (const YamlNode* partner = names.find("partner")) {
    choice.partnerName = reader.text(*partner);
  }
  start.names = std::move(choice);
}

void readGame(YamlReader& reader, const YamlNode& route, AutotestStart& start) {
  if (const YamlNode* newGame = route.find("new_game")) {
    start.newGameChain = newGameChainNamed(reader.text(*newGame));
    if (!start.newGameChain) {
      reader.fail(*newGame, "new_game must be original or seeded");
    }
  }
  if (const YamlNode* names = route.find("names")) {
    readNames(reader, *names, start);
  }
  if (const YamlNode* settings = route.find("settings")) {
    start.settings = std::filesystem::path{reader.text(*settings)};
  }
  if (const YamlNode* save = route.find("load_save")) {
    start.loadSave = std::filesystem::path{reader.text(*save)};
    if (start.mainMenu || start.newGameChain) {
      reader.fail(*save, "load_save starts a saved game: no main_menu or new_game with it");
    }
    if (start.names) {
      reader.fail(*save, "load_save keeps the save's names: no names with it");
    }
  }
}

void readStart(YamlReader& reader, const YamlNode& route, AutotestRoute& read) {
  readScreens(reader, route, read.start);
  if (const YamlNode* walk = route.find("walk_control")) {
    const std::string control = reader.text(*walk);
    if (control == "mouse" || control == "keys") {
      read.start.walksWithMouse = control == "mouse";
    } else {
      reader.fail(*walk, "walk_control is keys or mouse");
    }
  }
  if (const YamlNode* movies = route.find("movies")) {
    read.start.movies = reader.boolean(*movies);
  }
  if (const YamlNode* textFit = route.find("text_fit")) {
    read.textFit = reader.boolean(*textFit);
  }
  readGame(reader, route, read.start);
}

void readDevice(YamlReader& reader, const YamlNode& route, AutotestRoute& read) {
  const YamlNode& device = reader.field(route, "device");
  if (const auto known = autotestDeviceNamed(reader.text(device))) {
    read.device = *known;
  } else {
    reader.fail(device, "the device must be keyboard, gamepad or mouse");
  }
  if (const YamlNode* gamepad = route.find("gamepad")) {
    if (const auto family = gamepadFamilyNamed(reader.text(*gamepad))) {
      read.gamepadFamily = *family;
    } else {
      reader.fail(*gamepad, "unknown gamepad family");
    }
  }
}

} // namespace

core::Result<AutotestRoute> parseAutotestRoute(std::string_view yaml) {
  auto document = core::parseYaml(yaml);
  if (!document) {
    return std::unexpected{document.error()};
  }
  YamlReader reader;
  AutotestRoute route;
  if (!reader.expectKeys(*document, "route", {"name", "device", "steps"},
                         {"gamepad", "timeout", "main_menu", "boot_screen", "language_first",
                          "skin_first", "new_game_rules", "new_game_randomizer", "new_game_scene",
                          "walk_control", "new_game", "names", "load_save", "settings", "movies",
                          "text_fit"})) {
    return reader.finish(std::move(route), "autotest route");
  }
  route.name = reader.text(reader.field(*document, "name"));
  readDevice(reader, *document, route);
  readStart(reader, *document, route);
  if (const YamlNode* timeout = document->find("timeout")) {
    route.timeout = reader.number(*timeout);
  }
  readAutotestSteps(reader, reader.field(*document, "steps"), route.steps);
  return reader.finish(std::move(route), "autotest route");
}

} // namespace dwe::app
