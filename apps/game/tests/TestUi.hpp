#pragma once

#include <dwe/assets/asset_id.hpp>
#include <dwe/assets/file_system.hpp>
#include <dwe/assets/virtual_file_system.hpp>
#include <dwe/localization/catalog.hpp>
#include <dwe/ui/ui.hpp>

#include <doctest/doctest.h>

#include <filesystem>
#include <fstream>
#include <iterator>
#include <memory>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "TestPackMount.hpp"

namespace dwe::app::test_ui {

// The packs' texts in a language; the running case fails when they do not load.
inline std::unique_ptr<localization::Catalog> loadTexts(const assets::VirtualFileSystem& files,
                                                        std::string_view language) {
  auto catalog = localization::Catalog::load(files, language);
  REQUIRE_MESSAGE(catalog.has_value(), catalog.error().message);
  return std::make_unique<localization::Catalog>(std::move(*catalog));
}

// A 1280x720 UI over the packs, with no clock, scripts or cursor of its own.
inline std::unique_ptr<ui::Ui> createUi(const assets::VirtualFileSystem& files,
                                        const localization::Catalog& texts) {
  auto created = ui::Ui::create(ui::UiDesc{.files = &files,
                                           .texts = &texts,
                                           .width = 1280,
                                           .height = 720,
                                           .clock = {},
                                           .scripts = {},
                                           .cursor = {}});
  REQUIRE_MESSAGE(created.has_value(), created.error().message);
  return std::move(*created);
}

// A file a test writes into the packs before they mount.
struct PackFile {
  std::string path;
  std::string text;
};

// A packs/tests pack whose window document has this style.
inline std::vector<PackFile> windowStylePack(std::string_view windowStyle) {
  return {{.path = "packs/tests/pack.yaml",
           .text = "id: tests\nversion: 0.1.0\nlayer: base\npriority: 2\n"},
          {.path = "packs/tests/ui/window/document.rml",
           .text = std::string{R"(<rml><head><link type="text/rcss" href="../common/base.rcss"/>
<style>#window { position: absolute; background-color: #000080; )"} +
                   std::string{windowStyle} +
                   R"( }</style></head><body><div id="window"></div></body></rml>)"}};
}

struct GamePackUiDesc {
  std::string_view language = "en";
  std::vector<PackFile> extra;
  // Mounts packs/tests above the game pack.
  bool testsPack = false;
};

// The game pack from the source tree in memory beside an empty base pack, its texts and its UI.
struct GamePackUi {
  assets::MemoryFileSystem memory;
  std::unique_ptr<assets::VirtualFileSystem> files;
  std::unique_ptr<localization::Catalog> texts;
  std::unique_ptr<ui::Ui> ui;

  explicit GamePackUi(const GamePackUiDesc& desc = {}) {
    const std::filesystem::path pack{DWE_GAME_PACK};
    for (const auto& entry : std::filesystem::recursive_directory_iterator{pack}) {
      if (entry.is_regular_file()) {
        std::ifstream stream{entry.path(), std::ios::binary};
        memory.addFile(
            std::filesystem::path{"packs/game"} / entry.path().lexically_relative(pack),
            std::string{std::istreambuf_iterator<char>{stream}, std::istreambuf_iterator<char>{}});
      }
    }
    memory.addFile("packs/base/pack.yaml", "id: base\nversion: 0.1.0\nlayer: base\npriority: 0\n");
    for (const PackFile& file : desc.extra) {
      memory.addFile(file.path, file.text);
    }
    std::vector<assets::PackLocation> locations;
    for (const std::string_view root : {"packs/base", "packs/game", "packs/tests"}) {
      if (root != "packs/tests" || desc.testsPack) {
        locations.push_back(assets::PackLocation{.fileSystem = &memory,
                                                 .root = std::string{root},
                                                 .origin = assets::PackOrigin::Engine});
      }
    }
    files = test_support::mountTestPacks(locations);
    texts = loadTexts(*files, desc.language);
    ui = createUi(*files, *texts);
  }

  // Loads a document of the packs under a name.
  void load(std::string_view name, std::string_view asset) const {
    auto document = assets::AssetId::parse(asset);
    REQUIRE_MESSAGE(document.has_value(), document.error().message);
    auto loaded = ui->loadDocument(name, *document);
    REQUIRE_MESSAGE(loaded.has_value(), loaded.error().message);
  }
};

} // namespace dwe::app::test_ui
