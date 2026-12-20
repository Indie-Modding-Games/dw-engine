#pragma once

#include <FileSystem.hpp>
#include <LocalizationCatalog.hpp>
#include <RmlUiBackend.hpp>
#include <Ui.hpp>
#include <UiLook.hpp>
#include <VirtualFileSystem.hpp>

#include <doctest/doctest.h>

#include <algorithm>
#include <array>
#include <cstdint>
#include <filesystem>
#include <format>
#include <iterator>
#include <memory>
#include <string>
#include <string_view>
#include <utility>

#include "TestPackMount.hpp"
#include "packages/engine/ui_rmlui/tests/game_pack_fixture.hpp"

namespace dwe::app::testing {

// Whether the stand-in base pack has the images dwx extracts from the disc, which the original skin
// needs.
enum class DiscArt : std::uint8_t { Missing, Extracted };

// The game pack, the classic UI and the test skin's pack from the source tree over a stand-in base
// pack, in memory.
struct Content {
  assets::MemoryFileSystem memory{ui::fixture::packsInMemory()};
  std::unique_ptr<assets::VirtualFileSystem> files;
  std::unique_ptr<localization::Catalog> texts;
  std::unique_ptr<ui::Ui> ui;

  explicit Content(DiscArt art = DiscArt::Missing) {
    ui::fixture::copyFolder(memory, DWE_SKIN_TEST_PACK, "packs/test_contrast");
    if (art == DiscArt::Missing) {
      removeOriginalArt();
    }
    // The engine's own packs and the test skin's mod pack, as the game mounts them.
    const std::array locations{
        assets::PackLocation{
            .fileSystem = &memory, .root = "packs/base", .origin = assets::PackOrigin::Engine},
        assets::PackLocation{
            .fileSystem = &memory, .root = "packs/game", .origin = assets::PackOrigin::Engine},
        assets::PackLocation{.fileSystem = &memory,
                             .root = std::string{ui::fixture::ClassicUiRoot},
                             .origin = assets::PackOrigin::Engine},
        assets::PackLocation{.fileSystem = &memory,
                             .root = "packs/test_contrast",
                             .origin = assets::PackOrigin::Mod}};
    files = test_support::mountTestPacks(locations);
    texts = std::make_unique<localization::Catalog>(ui::fixture::Screen::catalog(*files, "en"));
    // 1280x720, the UI's default size.
    auto created = ui::createUi({.files = files.get(),
                                 .texts = texts.get(),
                                 .clock = {},
                                 .cursor = {},
                                 .engineCode = ui::fixture::engineCode()},
                                ui::RmlUiBackend::entry());
    REQUIRE_MESSAGE(created.has_value(), created.error().message);
    ui = std::move(*created);
  }

  // Takes out the stand-ins for the images dwx extracts from the disc: everything of the base pack
  // but its manifest.
  void removeOriginalArt() {
    auto art = memory.listFiles("packs/base");
    REQUIRE_MESSAGE(art.has_value(), art.error().message);
    for (const std::string& file : *art) {
      if (file != "pack.yaml") {
        memory.removeFile(std::filesystem::path{"packs/base"} / file);
      }
    }
  }

  [[nodiscard]] ui::UiValue published() const { return ui->setting(ui::UiSkinSetting); }

  // Loads one of the game pack's documents, hidden, as the game does at start.
  void load(std::string_view name) const {
    const auto asset = assets::AssetId::parse(std::format("ui/{}/document", name));
    REQUIRE(asset.has_value());
    REQUIRE(ui->loadDocument(name, *asset));
  }

  // The skin picker's row of a skin: the skins the player can pick, in their order, from 1. A
  // hidden skin (the modern base) has no row.
  [[nodiscard]] std::string rowOf(std::string_view skin) const {
    const auto offered = ui->offeredSkins();
    const auto found = std::ranges::find(offered, skin);
    REQUIRE(found != offered.end());
    return std::to_string(std::distance(offered.begin(), found) + 1);
  }
};

} // namespace dwe::app::testing
