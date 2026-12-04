#include <dwe/ui/skin.hpp>

#include <doctest/doctest.h>

#include <filesystem>
#include <regex>
#include <set>
#include <sstream>
#include <string>
#include <string_view>
#include <vector>

#include "UiContractFiles.hpp"

namespace dwe::app {
namespace {

using ui_contract_files::interfaceFiles;
using ui_contract_files::readSkin;
using ui_contract_files::readText;
using ui_contract_files::skinFolders;

// The generated names a document sends with: `commands.BagUse`, `option_ids.Vsync` (the tables of
// api/commands.lua, which contract.yaml generates).
std::set<std::string> generatedSendNames(const std::filesystem::path& generated) {
  const std::regex tableStart{R"(^(\w+) = \{)"};
  const std::regex row{R"(^\s+(\w+) = ")"};
  std::set<std::string> names;
  std::string table;
  std::istringstream lines{readText(generated)};
  for (std::string line; std::getline(lines, line);) {
    if (std::smatch found; std::regex_search(line, found, tableStart)) {
      table = found[1].str();
    } else if (std::regex_search(line, found, row)) {
      names.insert(table + "." + found[1].str());
    }
  }
  return names;
}

} // namespace

TEST_CASE("a skin only restyles: no markup, no Lua, and layout options the documents know") {
  // A layout option is known when a script reads it (ui.layout("menu")) or a style sheet styles
  // its class (.layout-menu-original).
  const std::regex read{R"(ui\.layout\(\s*["']([^"']+)["']\s*\))"};
  const std::regex styled{R"(layout-([a-z0-9_]+)-)"};
  std::set<std::string> known;
  for (const std::filesystem::path& file : interfaceFiles(".lua")) {
    const std::string text = readText(file);
    for (std::sregex_iterator found{text.begin(), text.end(), read};
         found != std::sregex_iterator{}; ++found) {
      known.insert((*found)[1].str());
    }
  }
  for (const std::filesystem::path& file : interfaceFiles(".rcss")) {
    const std::string text = readText(file);
    for (std::sregex_iterator found{text.begin(), text.end(), styled};
         found != std::sregex_iterator{}; ++found) {
      known.insert((*found)[1].str());
    }
  }
  const std::vector<std::filesystem::path> folders = skinFolders();
  REQUIRE(folders.size() >= 3);
  for (const std::filesystem::path& folder : folders) {
    for (const auto& entry : std::filesystem::recursive_directory_iterator{folder}) {
      const std::filesystem::path extension = entry.path().extension();
      CHECK_MESSAGE((extension != ".lua" && extension != ".rml"),
                    std::format("{}: a skin restyles the UI's documents and holds no markup or "
                                "Lua of its own",
                                entry.path().lexically_relative(folder.parent_path()).string()));
    }
    const ui::Skin skin = readSkin(folder);
    for (const auto& [screen, options] : skin.layout) {
      for (const auto& [option, value] : options) {
        CHECK_MESSAGE(known.contains(option),
                      std::format("skin {}: layout {}: {} is read by no script and styled by no "
                                  "sheet",
                                  skin.id, screen, option));
      }
    }
  }
}

TEST_CASE("every interface sends commands by their generated names, never by a literal string") {
  const std::filesystem::path generated =
      std::filesystem::path{DWE_GAME_PACK} / "ui" / "api" / "commands.lua";
  const std::set<std::string> names = generatedSendNames(generated);
  REQUIRE_FALSE(names.empty());
  const std::regex literal{R"(ui\.send\(\s*["'])"};
  const std::regex constant{R"(\b(?:commands|option_ids)\.\w+)"};
  for (const std::string_view extension : {".lua", ".rml"}) {
    for (const std::filesystem::path& file : interfaceFiles(extension)) {
      const std::string text = file == generated ? std::string{} : readText(file);
      CHECK_MESSAGE(!std::regex_search(text, literal),
                    std::format("{} sends a command by a literal name", file.string()));
      for (std::sregex_iterator found{text.begin(), text.end(), constant};
           found != std::sregex_iterator{}; ++found) {
        CHECK_MESSAGE(
            names.contains(found->str()),
            std::format("{} sends {}, which contract.yaml lacks", file.string(), found->str()));
      }
    }
  }
}

TEST_CASE("no interface script asks which skin is on or reads a skin's classes") {
  // A script that needs to know how a skin lays a screen out reads ui.layout; the classes a skin
  // puts on elements (document_classes) are only the sheets'.
  std::set<std::string> skinClasses;
  for (const std::filesystem::path& folder : skinFolders()) {
    for (const auto& [document, elements] : readSkin(folder).documentClasses) {
      for (const auto& [element, classes] : elements) {
        skinClasses.insert(classes.begin(), classes.end());
      }
    }
  }
  REQUIRE_FALSE(skinClasses.empty());
  const std::regex asksSkin{
      R"((ui\.setting|options\.get)\(\s*["']ui_skin["']\s*\)\s*[=~]=\s*["'])"
      R"(|["'][^"']*["']\s*[=~]=\s*(ui\.setting|options\.get)\(\s*["']ui_skin["'])"};
  const std::regex classCall{R"((has_class|set_class)\(\s*["']([^"']+)["'])"};
  for (const std::filesystem::path& file : interfaceFiles(".lua")) {
    const std::string text = readText(file);
    const std::string where =
        file.filename().string() + " in " + file.parent_path().filename().string();
    CHECK_MESSAGE(!std::regex_search(text, asksSkin),
                  std::format("{} compares ui_skin with a skin's id", where));
    for (std::sregex_iterator found{text.begin(), text.end(), classCall};
         found != std::sregex_iterator{}; ++found) {
      const std::string name = (*found)[2].str();
      const bool skinClass = skinClasses.contains(name) || name.starts_with("skin-") ||
                             name.starts_with(ui::LayoutClassPrefix);
      CHECK_MESSAGE(!skinClass, std::format("{} uses {}(\"{}\"), a skin's class", where,
                                            (*found)[1].str(), name));
    }
  }
}

} // namespace dwe::app
