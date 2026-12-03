#include <UiContract.hpp>
#include <dwe/ui/skin.hpp>
#include <dwe/ui/ui_contract.hpp>

#include <doctest/doctest.h>

#include <algorithm>
#include <array>
#include <cstdlib>
#include <filesystem>
#include <format>
#include <fstream>
#include <iterator>
#include <map>
#include <ranges>
#include <regex>
#include <set>
#include <sstream>
#include <string>
#include <string_view>
#include <vector>

namespace dwe::app {
namespace {

constexpr std::string_view GeneratedStart = "<!-- ui-api:generated -->";
constexpr std::string_view GeneratedEnd = "<!-- /ui-api:generated -->";

// A screen and the scripts its documents run: the logic and the common scripts it links. A name
// that ends in / is a folder: every Lua file under it.
struct ScreenScripts {
  std::string_view screen;
  std::array<std::string_view, 6> files;
};

constexpr auto Screens = std::to_array<ScreenScripts>({
    {.screen = "hud", .files = {"hud/presenter.lua", "hud/view.lua", "hud/document.rml"}},
    {.screen = "pause_menu",
     .files = {"common/ui_skin_choice.lua", "common/original_box.lua", "common/panel_enter.lua",
               "common/game_options.lua", "pause_menu/", "pause_menu/document.rml"}},
    {.screen = "partner_menu",
     .files = {"common/original_box.lua", "common/panel_enter.lua", "common/bag_slot.lua",
               "common/screen_fit.lua", "partner_menu/", "partner_menu/document.rml"}},
    {.screen = "skin_picker", .files = {"skin_picker/logic.lua", "skin_picker/document.rml"}},
    // The notices.
    {.screen = "pause_box", .files = {"pause_box/logic.lua", "pause_box/document.rml"}},
    {.screen = "field_item_notice",
     .files = {"common/screen_fit.lua", "common/original_box.lua", "field_item_notice/logic.lua",
               "field_item_notice/document.rml"}},
    {.screen = "award_notice",
     .files = {"common/screen_fit.lua", "award_notice/logic.lua", "award_notice/document.rml"}},
    {.screen = "fishing_notice",
     .files = {"fishing_notice/logic.lua", "fishing_notice/document.rml"}},
    {.screen = "save_indicator",
     .files = {"save_indicator/logic.lua", "save_indicator/document.rml"}},
    {.screen = "money_box", .files = {"money_box/logic.lua", "money_box/document.rml"}},
    {.screen = "bird_transport",
     .files = {"bird_transport/logic.lua", "bird_transport/document.rml"}},
    {.screen = "lives_box", .files = {"lives_box/logic.lua", "lives_box/document.rml"}},
    {.screen = "ui_notice", .files = {"ui_notice/logic.lua", "ui_notice/document.rml"}},
    {.screen = "software_notice",
     .files = {"software_notice/logic.lua", "software_notice/document.rml"}},
    {.screen = "coop_hud", .files = {"coop_hud/logic.lua", "coop_hud/document.rml"}},
    {.screen = "coop_duel", .files = {"coop_duel/logic.lua", "coop_duel/document.rml"}},
    {.screen = "care_hud", .files = {"care_hud/logic.lua", "care_hud/document.rml"}},
    {.screen = "care_achievements",
     .files = {"care_achievements/logic.lua", "care_achievements/document.rml"}},
    {.screen = "battle", .files = {"common/battle/", "battle/", "battle/document.rml"}},
    {.screen = "tournament_match",
     .files = {"tournament_match/logic.lua", "tournament_match/document.rml"}},
    {.screen = "versus",
     .files = {"common/hud_digits.lua", "common/battle/", "versus/", "versus/document.rml"}},
    // The online rooms.
    {.screen = "online_rooms",
     .files = {"common/screen_fit.lua", "common/fit_text.lua", "common/text_field_prompts.lua",
               "online_rooms/logic.lua", "online_rooms/document.rml"}},
    {.screen = "online_room",
     .files = {"common/screen_fit.lua", "common/fit_text.lua", "online_room/logic.lua",
               "online_room/document.rml"}},
    // The story's boxes.
    {.screen = "story_textbox",
     .files = {"common/fit_text.lua", "common/screen_fit.lua", "story_textbox/logic.lua",
               "story_textbox/document.rml"}},
    {.screen = "dialog", .files = {"dialog/logic.lua", "dialog/document.rml"}},
    {.screen = "naming_box", .files = {"naming_box/logic.lua", "naming_box/document.rml"}},
});

// The screens that read the game and ask it only through the UI API's namespaces: no ui.setting
// or ui.send of their own (a name that ends in / is every Lua file under that folder).
constexpr auto ApiOnlyScripts = std::to_array<std::string_view>({
    "battle/",
    "common/battle/",
    "tournament_match/logic.lua",
    "versus/",
    "online_rooms/logic.lua",
    "online_rooms/document.rml",
    "online_room/logic.lua",
    "online_room/document.rml",
    "story_textbox/logic.lua",
    "dialog/logic.lua",
    "dialog/document.rml",
    "naming_box/logic.lua",
    "care_hud/logic.lua",
    "care_achievements/logic.lua",
});

std::string readText(const std::filesystem::path& path) {
  std::ifstream stream{path, std::ios::binary};
  REQUIRE_MESSAGE(stream.good(), path.string());
  return {std::istreambuf_iterator<char>{stream}, std::istreambuf_iterator<char>{}};
}

bool writeRequested() {
  // NOLINTNEXTLINE(concurrency-mt-unsafe)
  const char* write = std::getenv("DWE_WRITE_API_DOC");
  return write != nullptr && std::string_view{write} == "1";
}

void writeText(const std::filesystem::path& path, const std::string& text) {
  std::ofstream out{path, std::ios::binary};
  out << text;
  REQUIRE(out.good());
}

// Whether a literal name a document reads or sends is in the contract: a setting it reads is a
// setting or an option, a name it sends a command or an option, a name it reports a report.
bool declared(std::string_view screen, std::string_view call, std::string_view name) {
  const auto contract = contract::gameUiContract();
  if (call == "setting") {
    return ui::findContractEntry(contract, screen, ui::UiContractKind::Setting, name) != nullptr ||
           ui::findContractEntry(contract, screen, ui::UiContractKind::Option, name) != nullptr;
  }
  if (call == "report") {
    return ui::findContractEntry(contract, screen, ui::UiContractKind::Report, name) != nullptr;
  }
  return ui::findContractEntry(contract, screen, ui::UiContractKind::Command, name) != nullptr ||
         ui::findContractEntry(contract, screen, ui::UiContractKind::Option, name) != nullptr;
}

// A match of a regex with two groups in a script of a screen the contract covers.
struct ScriptMatch {
  std::string_view screen;
  std::string file;
  std::string first;
  std::string second;
};

// The files under `root` with an extension, sorted.
std::vector<std::filesystem::path> filesUnder(const std::filesystem::path& root,
                                              std::string_view extension) {
  std::vector<std::filesystem::path> files;
  for (const auto& entry : std::filesystem::recursive_directory_iterator{root}) {
    if (entry.is_regular_file() && entry.path().extension() == extension) {
      files.push_back(entry.path());
    }
  }
  std::ranges::sort(files);
  return files;
}

// The scripts an entry of a list names, relative to the pack's ui/ folder: the file itself, or
// every Lua file under a folder.
std::vector<std::string> scriptsOf(std::string_view entry) {
  if (!entry.ends_with('/')) {
    return {std::string{entry}};
  }
  const std::filesystem::path ui = std::filesystem::path{DWE_GAME_PACK} / "ui";
  std::vector<std::string> scripts;
  for (const std::filesystem::path& file : filesUnder(ui / entry, ".lua")) {
    scripts.push_back(file.lexically_relative(ui).generic_string());
  }
  REQUIRE_MESSAGE(!scripts.empty(), entry);
  return scripts;
}

void appendMatches(std::vector<ScriptMatch>& matches, std::string_view screen,
                   const std::string& file, const std::regex& pattern) {
  const std::string text = readText(std::filesystem::path{DWE_GAME_PACK} / "ui" / file);
  for (std::sregex_iterator found{text.begin(), text.end(), pattern};
       found != std::sregex_iterator{}; ++found) {
    matches.push_back(
        {.screen = screen, .file = file, .first = (*found)[1].str(), .second = (*found)[2].str()});
  }
}

std::vector<ScriptMatch> screenScriptMatches(const std::regex& pattern) {
  std::vector<ScriptMatch> matches;
  for (const ScreenScripts& screen : Screens) {
    for (const std::string_view entry :
         std::views::filter(screen.files, [](std::string_view name) { return !name.empty(); })) {
      for (const std::string& file : scriptsOf(entry)) {
        appendMatches(matches, screen.screen, file, pattern);
      }
    }
  }
  return matches;
}

// The UI API's adapters: packages/content/packs/game/ui/api/<namespace>.lua.
std::vector<std::filesystem::path> apiScripts() {
  return filesUnder(std::filesystem::path{DWE_GAME_PACK} / "ui" / "api", ".lua");
}

// The roots the skin and script walks cover: every pack and every test mod.
std::array<std::filesystem::path, 2> contentRoots() {
  return {std::filesystem::path{DWE_PACKS_DIR}, std::filesystem::path{DWE_TEST_MODS_DIR}};
}

// Every skin folder: a folder with a skin.yaml under some pack's ui/skins/.
std::vector<std::filesystem::path> skinFolders() {
  std::vector<std::filesystem::path> folders;
  for (const std::filesystem::path& root : contentRoots()) {
    for (const std::filesystem::path& yaml : filesUnder(root, ".yaml")) {
      if (yaml.filename() == "skin.yaml" &&
          yaml.parent_path().parent_path().filename() == "skins") {
        folders.push_back(yaml.parent_path());
      }
    }
  }
  return folders;
}

// Every file of an interface (under a ui/ folder) with an extension, in every pack and test mod,
// and every file of the example addons (packages/content/examples/ui-addons/).
std::vector<std::filesystem::path> interfaceFiles(std::string_view extension) {
  std::vector<std::filesystem::path> files = filesUnder(DWE_UI_EXAMPLES_DIR, extension);
  for (const std::filesystem::path& root : contentRoots()) {
    for (const std::filesystem::path& file : filesUnder(root, extension)) {
      for (const std::filesystem::path& part : file.lexically_relative(root)) {
        if (part == "ui") {
          files.push_back(file);
          break;
        }
      }
    }
  }
  return files;
}

ui::Skin readSkin(const std::filesystem::path& folder) {
  auto skin = ui::parseSkin(readText(folder / "skin.yaml"));
  REQUIRE_MESSAGE(skin.has_value(), folder.string());
  return std::move(*skin);
}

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

TEST_CASE("the UI API page, its JSON twin and its Lua definitions list the game's UI contract") {
  // DWE_WRITE_API_DOC=1 rewrites them instead of checking them.
  const std::filesystem::path page = std::filesystem::path{DWE_DOCS_DIR} / "modding" / "ui-api.md";
  const std::string markdown = ui::contractMarkdown(contract::gameUiContract());
  std::string text = readText(page);
  const std::size_t start = text.find(GeneratedStart);
  const std::size_t end = text.find(GeneratedEnd);
  REQUIRE(start != std::string::npos);
  REQUIRE(end != std::string::npos);
  const std::size_t from = start + GeneratedStart.size();
  REQUIRE(from <= end);

  const std::filesystem::path json =
      std::filesystem::path{DWE_SCHEMA_DIR} / "ui_api" / "ui_api.json";
  const std::string generatedJson = ui::contractJson(contract::gameUiContract());
  const std::filesystem::path stubs =
      std::filesystem::path{DWE_SCHEMA_DIR} / "ui_api" / "ui_api.d.lua";
  const std::string generatedStubs = ui::contractLuaStubs(contract::gameUiContract());
  if (writeRequested()) {
    text.replace(from, end - from, markdown);
    writeText(page, text);
    writeText(json, generatedJson);
    writeText(stubs, generatedStubs);
    return;
  }
  CHECK_MESSAGE(text.substr(from, end - from) == markdown,
                "apps/docs/modding/ui-api.md is out of date: run the game tests with "
                "DWE_WRITE_API_DOC=1");
  CHECK_MESSAGE(
      readText(json) == generatedJson,
      "packages/content/schemas/ui_api/ui_api.json is out of date: run the game tests with "
      "DWE_WRITE_API_DOC=1");
  CHECK_MESSAGE(
      readText(stubs) == generatedStubs,
      "packages/content/schemas/ui_api/ui_api.d.lua is out of date: run the game tests with "
      "DWE_WRITE_API_DOC=1");
}

TEST_CASE("every setting a screen's scripts read and every name they send is in the contract") {
  // A literal name only: a name built at run time (`"hud.meter." .. index`) is the prefix of a
  // declared pattern and is left out.
  const std::regex call{R"(ui\.(setting|send|report)\(\s*["']([^"']+)["']\s*[,)])"};
  for (const ScriptMatch& found : screenScriptMatches(call)) {
    CHECK_MESSAGE(declared(found.screen, found.first, found.second),
                  std::format("{}: {} uses ui.{}(\"{}\"), which contract.yaml lacks", found.screen,
                              found.file, found.first, found.second));
  }
}

TEST_CASE("the battle's, the versus' and the story's screens read and ask the game only through "
          "the UI API") {
  const std::regex raw{R"(ui\.(setting|send|report)\s*\()"};
  const std::filesystem::path ui = std::filesystem::path{DWE_GAME_PACK} / "ui";
  for (const std::string_view entry : ApiOnlyScripts) {
    for (const std::string& file : scriptsOf(entry)) {
      CHECK_MESSAGE(!std::regex_search(readText(ui / file), raw),
                    std::format("{} reads a setting or sends a command of its own: it uses the UI "
                                "API's namespaces only",
                                file));
    }
  }
}

TEST_CASE("every argument a screen's scripts show another screen with is in the contract") {
  // ui.show("pause_menu", true, { entry = opened_on }): the names of a literal table, for the
  // screens the contract covers.
  const std::regex show{R"(ui\.show\(\s*["']([^"']+)["'][^{})]*\{([^}]*)\})"};
  const std::regex key{R"(([A-Za-z_][A-Za-z0-9_]*)\s*=)"};
  const auto contract = contract::gameUiContract();
  for (const ScriptMatch& found : screenScriptMatches(show)) {
    for (std::sregex_iterator name{found.second.begin(), found.second.end(), key};
         name != std::sregex_iterator{}; ++name) {
      const std::string argument = (*name)[1].str();
      CHECK_MESSAGE(ui::findContractEntry(contract, found.first, ui::UiContractKind::Argument,
                                          argument) != nullptr,
                    std::format("{}: {} shows {} with {}, which contract.yaml lacks", found.screen,
                                found.file, found.first, argument));
    }
  }
}

TEST_CASE("every function of the UI API's adapters is in the contract, and the other way round") {
  // `function bag.use(index)`: a query or an action of the namespace the file is named after.
  const std::regex definition{R"(^function ([a-z_]+)\.([a-z_]+)\()"};
  std::set<std::string> defined;
  REQUIRE_FALSE(apiScripts().empty());
  for (const std::filesystem::path& file : apiScripts()) {
    std::istringstream lines{readText(file)};
    for (std::string line; std::getline(lines, line);) {
      std::smatch found;
      if (!std::regex_search(line, found, definition)) {
        continue;
      }
      const std::string space = found[1].str();
      const std::string name = space + "." + found[2].str();
      CHECK_MESSAGE(
          space == file.stem().string(),
          std::format("{} defines {}, outside its namespace", file.filename().string(), name));
      const bool declared = ui::findContractEntry(contract::gameUiContract(), space,
                                                  ui::UiContractKind::Query, name) != nullptr ||
                            ui::findContractEntry(contract::gameUiContract(), space,
                                                  ui::UiContractKind::Action, name) != nullptr;
      CHECK_MESSAGE(declared, std::format("{} defines {}, which contract.yaml "
                                          "lacks",
                                          file.filename().string(), name));
      defined.insert(name);
    }
  }
  for (const ui::UiContractEntry& entry : contract::gameUiContract()) {
    if (entry.kind == ui::UiContractKind::Query || entry.kind == ui::UiContractKind::Action) {
      CHECK_MESSAGE(
          defined.contains(std::string{entry.name}),
          std::format("the contract declares {}, which no ui/api script defines", entry.name));
    }
  }
}

TEST_CASE("every event of the UI API comes from the settings the contract names") {
  // event_source("bag.revision", "bag.changed"); a setting named by a variable (the options' loop)
  // stands for the contract's source "@options".
  // A third argument (event_source("battle.active", "battle.started", true)) fires only on that
  // value; the event still comes from the setting.
  const std::regex literal{
      R"(event_source\(\s*["']([^"']+)["']\s*,\s*["']([^"']+)["']\s*(,[^)]*)?\))"};
  const std::regex looped{
      R"(event_source\(\s*[A-Za-z_][A-Za-z0-9_.]*\s*,\s*["']([^"']+)["']\s*\))"};
  std::map<std::string, std::set<std::string>> fired;
  std::set<std::string> everyOption;
  for (const std::filesystem::path& file : apiScripts()) {
    const std::string text = readText(file);
    for (std::sregex_iterator found{text.begin(), text.end(), literal};
         found != std::sregex_iterator{}; ++found) {
      fired[(*found)[2].str()].insert((*found)[1].str());
    }
    for (std::sregex_iterator found{text.begin(), text.end(), looped};
         found != std::sregex_iterator{}; ++found) {
      everyOption.insert((*found)[1].str());
    }
  }
  std::set<std::string> declared;
  for (const ui::UiContractEntry& entry : contract::gameUiContract()) {
    if (entry.kind != ui::UiContractKind::Event) {
      continue;
    }
    const std::string name{entry.name};
    declared.insert(name);
    if (entry.source == "@options") {
      CHECK_MESSAGE(everyOption.contains(name), std::format("{} fires on no option", name));
      continue;
    }
    std::istringstream sources{std::string{entry.source}};
    std::set<std::string> named;
    for (std::string setting; sources >> setting;) {
      named.insert(setting);
      const bool declaredSetting = contract::declaresName(ui::UiContractKind::Setting, setting) ||
                                   contract::declaresName(ui::UiContractKind::Option, setting);
      CHECK_MESSAGE(
          declaredSetting,
          std::format("{} comes from {}, which the contract does not declare", name, setting));
    }
    CHECK_MESSAGE(fired[name] == named,
                  std::format("the ui/api scripts fire {} from other settings than the "
                              "contract's source",
                              name));
  }
  for (const auto& [event, settings] : fired) {
    CHECK_MESSAGE(declared.contains(event),
                  std::format("ui/api fires {}, which the contract lacks", event));
  }
  for (const std::string& event : everyOption) {
    CHECK_MESSAGE(declared.contains(event),
                  std::format("ui/api fires {}, which the contract lacks", event));
  }
}

TEST_CASE("the UI API's adapters read and send only names in the contract") {
  const std::regex call{R"(ui\.(setting|send|report)\(\s*["']([^"']+)["']\s*[,)])"};
  for (const std::filesystem::path& file : apiScripts()) {
    const std::string text = readText(file);
    for (std::sregex_iterator found{text.begin(), text.end(), call};
         found != std::sregex_iterator{}; ++found) {
      const std::string kind = (*found)[1].str();
      const std::string name = (*found)[2].str();
      const bool declared = contract::declaresName(ui::UiContractKind::Option, name) ||
                            contract::declaresName(kind == "setting"  ? ui::UiContractKind::Setting
                                                   : kind == "report" ? ui::UiContractKind::Report
                                                                      : ui::UiContractKind::Command,
                                                   name);
      CHECK_MESSAGE(declared, std::format("{} uses ui.{}(\"{}\"), which contract.yaml lacks",
                                          file.filename().string(), kind, name));
    }
  }
}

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
