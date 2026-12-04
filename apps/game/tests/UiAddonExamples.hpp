#pragma once

#include <dwe/assets/file_system.hpp>
#include <dwe/assets/virtual_file_system.hpp>
#include <dwe/content/user_ui_addons.hpp>
#include <dwe/localization/catalog.hpp>
#include <dwe/test_support/temp_folder.hpp>
#include <dwe/test_support/zip_writer.hpp>
#include <dwe/ui/ui_addon.hpp>

#include <doctest/doctest.h>

#include <algorithm>
#include <cstdint>
#include <filesystem>
#include <format>
#include <fstream>
#include <memory>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "GamePackUi.hpp"
#include "TestPackMount.hpp"
#include "UiContractFiles.hpp"

// The example addons installed as a player would, for the addon tests (ui_addon_examples_tests.cpp,
// UiAddonExampleScreensTests.cpp).
namespace dwe::app::ui_addon_examples {

using ui_contract_files::readText;

// Every example: a folder of packages/content/examples/ui-addons/, sorted.
inline std::vector<std::filesystem::path> examples() {
  std::vector<std::filesystem::path> folders;
  for (const auto& entry : std::filesystem::directory_iterator{DWE_UI_EXAMPLES_DIR}) {
    if (entry.is_directory()) {
      folders.push_back(entry.path());
    }
  }
  std::ranges::sort(folders);
  return folders;
}

// The errors and warnings written to the log since the last clear() (ui_addon_examples_tests.cpp).
class Problems {
public:
  Problems();
  static void clear();
  [[nodiscard]] static std::string joined();

private:
  static std::vector<std::string>& lines();
};

// How a player installs an example: its folder, or a .zip of it with addon.yaml at the root or
// with the folder in it.
enum class Copied : std::uint8_t {
  Folder,
  ZipRoot,
  ZipFolder,
};

// The game pack and one example copied where a player puts it: ui/addons/<folder>/ of a mod pack,
// or a .zip in ui/addons/ of the user data folder (content::UserUiAddonsFileSystem).
struct Installed {
  assets::MemoryFileSystem memory;
  test_support::TempFolder userData;
  std::unique_ptr<content::UserUiAddonsFileSystem> userAddons;
  std::unique_ptr<assets::VirtualFileSystem> files;
  std::unique_ptr<localization::Catalog> texts;

  explicit Installed(const std::filesystem::path& example, Copied copied = Copied::Folder) {
    const auto copy = [this](const std::filesystem::path& from, const std::filesystem::path& to) {
      for (const auto& entry : std::filesystem::recursive_directory_iterator{from}) {
        if (entry.is_regular_file()) {
          memory.addFile(to / entry.path().lexically_relative(from), readText(entry.path()));
        }
      }
    };
    copy(DWE_GAME_PACK, "packs/game");
    memory.addFile("packs/base/pack.yaml", "id: base\nversion: 0.1.0\nlayer: base\npriority: 0\n");
    const auto location = [this](std::string_view root, assets::PackOrigin origin) {
      return assets::PackLocation{
          .fileSystem = &memory, .root = std::string{root}, .origin = origin};
    };
    std::vector locations{location("packs/base", assets::PackOrigin::Engine),
                          location("packs/game", assets::PackOrigin::Engine)};
    if (copied == Copied::Folder) {
      copy(example, std::filesystem::path{"packs/addons/ui/addons"} / example.filename());
      memory.addFile("packs/addons/pack.yaml",
                     "id: addons\nversion: 0.1.0\nlayer: mods\npriority: 0\n");
      locations.push_back(location("packs/addons", assets::PackOrigin::Mod));
    } else {
      const std::string prefix =
          copied == Copied::ZipFolder ? example.filename().string() + "/" : std::string{};
      test_support::writeZip(userData.path() / "ui/addons" /
                                 std::format("{}.zip", example.filename().string()),
                             test_support::zipFilesOf(example, prefix));
      userAddons = std::make_unique<content::UserUiAddonsFileSystem>(userData.path());
      REQUIRE(userAddons->leftOutArchives().empty());
      REQUIRE(userAddons->hasAddons());
      locations.push_back(assets::PackLocation{.fileSystem = userAddons.get(),
                                               .root = userData.path(),
                                               .origin = assets::PackOrigin::Mod});
    }
    files = test_support::mountTestPacks(locations);
    texts = test::loadTexts(*files, "es");
  }

  [[nodiscard]] std::unique_ptr<ui::Ui> createUi() const {
    return test::createUi(files.get(), texts.get());
  }
};

// The one addon an example installs.
inline ui::UiAddon readExample(const Installed& installed, const std::filesystem::path& example) {
  const auto found = ui::findUiAddons(*installed.files);
  REQUIRE(found.size() == 1);
  CHECK(found[0].folder == std::format("ui/addons/{}", example.filename().string()));
  REQUIRE_MESSAGE(found[0].addon.has_value(), found[0].addon.error().message);
  return *found[0].addon;
}

// A plugin written for one test: one document with this body, run by this logic.lua.
inline std::filesystem::path writeProbePlugin(const std::filesystem::path& parent,
                                              std::string_view id, std::string_view body,
                                              std::string_view logic) {
  const std::filesystem::path probe = parent / id;
  std::filesystem::create_directories(probe);
  const auto write = [&](std::string_view name, std::string_view text) {
    std::ofstream{probe / name, std::ios::binary} << text;
  };
  write("addon.yaml",
        std::format("id: {}\nname: Probe\nversion: 1.0.0\nui_api: \"{}.{}\"\n"
                    "type: plugin\ndocuments:\n  - document\n",
                    id, ui::CurrentUiApiVersion.major, ui::CurrentUiApiVersion.minor));
  write("document.rml",
        std::format("<rml><head><script src=\"logic.lua\"></script></head><body>{}</body></rml>",
                    body));
  write("logic.lua", logic);
  return probe;
}

} // namespace dwe::app::ui_addon_examples
