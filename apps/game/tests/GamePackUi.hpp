#pragma once

#include <AssetId.hpp>
#include <FileSystem.hpp>
#include <LocalizationCatalog.hpp>
#include <RmlUiBackend.hpp>
#include <ScriptEngineCode.hpp>
#include <TestPackMount.hpp>
#include <TestSupportUiPacks.hpp>
#include <Ui.hpp>
#include <UiTableBackend.hpp>
#include <VirtualFileSystem.hpp>

#include <doctest/doctest.h>
#include <dwe_ui_contract.h>

#include <filesystem>
#include <fstream>
#include <functional>
#include <initializer_list>
#include <iterator>
#include <memory>
#include <string>
#include <string_view>
#include <utility>
#include <variant>
#include <vector>

namespace dwe::app::test {

// Where the classic UI's pack goes in memory, next to packs/game.
inline constexpr std::string_view ClassicUiRoot = "packs/ui_classic";

// The game pack's files (DWE_GAME_PACK) in memory under packs/game and the classic UI's under
// ClassicUiRoot, next to an empty base pack.
inline void addGamePack(assets::MemoryFileSystem& memory) {
  test_support::copyFolderToMemory(memory, DWE_GAME_PACK, "packs/game");
  test_support::copyFolderToMemory(memory, test_support::classicUiPack(), ClassicUiRoot);
  memory.addFile("packs/base/pack.yaml", "id: base\nversion: 0.1.0\nlayer: base\npriority: 0\n");
}

// The packs at these roots of the memory, mounted in order.
inline std::unique_ptr<assets::VirtualFileSystem>
mountPacks(assets::MemoryFileSystem& memory, std::initializer_list<std::string_view> roots) {
  std::vector<assets::PackLocation> locations;
  for (const std::string_view root : roots) {
    locations.push_back(
        {.fileSystem = &memory, .root = std::string{root}, .origin = assets::PackOrigin::Engine});
  }
  auto mounted = assets::VirtualFileSystem::mount(locations);
  REQUIRE_MESSAGE(mounted.has_value(), mounted.error().message);
  return std::make_unique<assets::VirtualFileSystem>(std::move(*mounted));
}

inline std::unique_ptr<localization::Catalog> loadTexts(const assets::VirtualFileSystem& files,
                                                        std::string_view language) {
  auto catalog = localization::Catalog::load(files, language);
  REQUIRE_MESSAGE(catalog.has_value(), catalog.error().message);
  return std::make_unique<localization::Catalog>(std::move(*catalog));
}

// A windowless 1280x720 UI over the files, with the texts.
inline std::unique_ptr<ui::Ui> createUi(const assets::VirtualFileSystem* files,
                                        const localization::Catalog* texts) {
  auto created = ui::createUi(ui::UiDesc{.files = files,
                                         .texts = texts,
                                         .width = 1280,
                                         .height = 720,
                                         .clock = {},
                                         .cursor = {},
                                         .engineCode = {.scripts = &script::checkEngineScript,
                                                        .documents = &script::checkEngineDocument},
                                         .contract = &dwe_ui_contract_table},
                              ui::tableBackend(&dwe_ui_backend_entry_rmlui));
  REQUIRE_MESSAGE(created.has_value(), created.error().message);
  return std::move(*created);
}

inline void loadDocument(ui::UiScreens& ui, std::string_view name, std::string_view asset) {
  auto document = assets::AssetId::parse(asset);
  REQUIRE_MESSAGE(document.has_value(), document.error().message);
  auto loaded = ui.loadDocument(name, *document);
  REQUIRE_MESSAGE(loaded.has_value(), loaded.error().message);
}

// A tests pack with a window document, whose style the test gives, mounted after the game's.
inline std::function<void(assets::MemoryFileSystem&)> windowPack(std::string_view windowStyle) {
  return [style = std::string{windowStyle}](assets::MemoryFileSystem& memory) {
    memory.addFile("packs/tests/pack.yaml",
                   "id: tests\nversion: 0.1.0\nlayer: base\npriority: 2\n");
    memory.addFile("packs/tests/ui/window/document.rml",
                   std::string{R"(<rml><head><link type="text/rcss" href="../common/base.rcss"/>
<style>#window { position: absolute; background-color: #000080; )"} +
                       style + R"( }</style></head><body><div id="window"></div></body></rml>)");
  };
}

// The game pack in memory and a UI on it with the language's texts. `addPacks` adds more files to
// the memory; a pack among them at `extraRoot` is mounted after the game's.
struct GamePackUi {
  assets::MemoryFileSystem memory;
  std::unique_ptr<assets::VirtualFileSystem> files;
  std::unique_ptr<localization::Catalog> texts;
  std::unique_ptr<ui::Ui> ui;

  explicit GamePackUi(std::string_view language,
                      const std::function<void(assets::MemoryFileSystem&)>& addPacks = {},
                      std::string_view extraRoot = {}) {
    addGamePack(memory);
    if (addPacks) {
      addPacks(memory);
    }
    files = extraRoot.empty()
                ? mountPacks(memory, {"packs/base", "packs/game", ClassicUiRoot})
                : mountPacks(memory, {"packs/base", "packs/game", ClassicUiRoot, extraRoot});
    texts = loadTexts(*files, language);
    ui = createUi(files.get(), texts.get());
  }

  void load(std::string_view name, std::string_view asset) const { loadDocument(*ui, name, asset); }
  [[nodiscard]] std::string text(std::string_view name) const {
    return std::get<std::string>(ui->setting(name));
  }
  [[nodiscard]] double number(std::string_view name) const {
    return std::get<double>(ui->setting(name));
  }
};

} // namespace dwe::app::test
