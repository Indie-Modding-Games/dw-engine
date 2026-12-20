#include <FileSystem.hpp>
#include <TestSupportUiPacks.hpp>

#include <doctest/doctest.h>

#include <cstddef>
#include <filesystem>
#include <fstream>
#include <ios>
#include <iterator>
#include <string>
#include <vector>

namespace dwe::ui {

namespace {

// Every skin file the game pack and the test mods ship: their style sheets and replacement
// documents.
std::vector<std::filesystem::path> shippedSkinFiles() {
  std::vector<std::filesystem::path> found;
  const std::filesystem::path testMods =
      std::filesystem::path{DWE_SKIN_TEST_PACK}.parent_path().parent_path();
  for (const std::filesystem::path& root : {test_support::classicUiPack(), testMods}) {
    for (const auto& entry : std::filesystem::recursive_directory_iterator{root}) {
      const std::string path = assets::pathText(entry.path());
      const std::string extension = assets::pathText(entry.path().extension());
      if (entry.is_regular_file() && path.contains("/ui/skins/") &&
          (extension == ".rcss" || extension == ".rml")) {
        found.push_back(entry.path());
      }
    }
  }
  return found;
}

} // namespace

TEST_CASE("a skin does not change navigation: no shipped skin sets a nav property") {
  const std::vector<std::filesystem::path> skinFiles = shippedSkinFiles();
  REQUIRE_FALSE(skinFiles.empty());
  for (const std::filesystem::path& file : skinFiles) {
    CAPTURE(assets::pathText(file));
    std::ifstream stream{file, std::ios::binary};
    const std::string text{std::istreambuf_iterator<char>{stream},
                           std::istreambuf_iterator<char>{}};
    CHECK_FALSE(text.contains("nav-"));
  }
}

TEST_CASE("no shipped skin paints a box's fill over its original-box border") {
  // RmlUi paints the first decorator of a list on top, as CSS does with backgrounds: a gradient
  // listed before original-box hides the border's lines and corner sprites.
  const std::vector<std::filesystem::path> skinFiles = shippedSkinFiles();
  REQUIRE_FALSE(skinFiles.empty());
  int bordered = 0;
  for (const std::filesystem::path& file : skinFiles) {
    std::ifstream stream{file, std::ios::binary};
    const std::string text{std::istreambuf_iterator<char>{stream},
                           std::istreambuf_iterator<char>{}};
    for (std::size_t at = text.find("decorator:"); at != std::string::npos;
         at = text.find("decorator:", at + 1)) {
      const std::string list = text.substr(at, text.find(';', at) - at);
      const std::size_t border = list.find("original-box");
      if (border == std::string::npos) {
        continue;
      }
      ++bordered;
      CAPTURE(assets::pathText(file));
      CAPTURE(list);
      CHECK(list.find("gradient(") > border);
    }
  }
  CHECK(bordered > 0);
}

} // namespace dwe::ui
