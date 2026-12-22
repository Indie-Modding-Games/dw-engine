#pragma once

#include <TestSupportUiPacks.hpp>
#include <UiSkin.hpp>

#include <doctest/doctest.h>

#include <algorithm>
#include <array>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <ranges>
#include <regex>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

// The pack and example files the UI contract tests walk (ui_contract_tests.cpp,
// UiInterfaceRulesTests.cpp).
namespace dwe::app::ui_contract_files {

inline std::string readText(const std::filesystem::path& path) {
  std::ifstream stream{path, std::ios::binary};
  REQUIRE_MESSAGE(stream.good(), path.string());
  return {std::istreambuf_iterator<char>{stream}, std::istreambuf_iterator<char>{}};
}

// What the pattern's first group holds, for each of its matches.
inline std::vector<std::string> firstGroups(const std::string& text, const std::regex& pattern) {
  std::vector<std::string> groups;
  for (std::sregex_iterator found{text.begin(), text.end(), pattern};
       found != std::sregex_iterator{}; ++found) {
    groups.push_back((*found)[1].str());
  }
  return groups;
}

// The files under `root` with an extension, sorted.
inline std::vector<std::filesystem::path> filesUnder(const std::filesystem::path& root,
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

// The roots the skin and script walks cover: every pack, the UI's packs and every test mod.
inline std::array<std::filesystem::path, 3> contentRoots() {
  return {std::filesystem::path{DWE_PACKS_DIR}, test_support::uiPacksFolder(),
          std::filesystem::path{DWE_TEST_MODS_DIR}};
}

// Every skin folder: a folder with a skin.yaml under some pack's ui/skins/.
inline std::vector<std::filesystem::path> skinFolders() {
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
inline std::vector<std::filesystem::path> interfaceFiles(std::string_view extension) {
  std::vector<std::filesystem::path> files = filesUnder(DWE_UI_EXAMPLES_DIR, extension);
  for (const std::filesystem::path& root : contentRoots()) {
    for (const std::filesystem::path& file : filesUnder(root, extension)) {
      const std::filesystem::path relative = file.lexically_relative(root);
      if (std::find(relative.begin(), relative.end(), std::filesystem::path{"ui"}) !=
          relative.end()) {
        files.push_back(file);
      }
    }
  }
  return files;
}

inline ui::Skin readSkin(const std::filesystem::path& folder) {
  auto skin = ui::parseSkin(readText(folder / "skin.yaml"));
  REQUIRE_MESSAGE(skin.has_value(), folder.string());
  return std::move(*skin);
}

} // namespace dwe::app::ui_contract_files
