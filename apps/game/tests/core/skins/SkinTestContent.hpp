#pragma once

#include <dwe/assets/file_system.hpp>
#include <dwe/assets/image.hpp>
#include <dwe/assets/virtual_file_system.hpp>
#include <dwe/localization/catalog.hpp>
#include <dwe/ui/skin.hpp>
#include <dwe/ui/ui.hpp>

#include <doctest/doctest.h>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

namespace dwe::app::testing {

// Whether the stand-in base pack has the images dwx extracts from the disc, which the original skin
// needs.
enum class DiscArt : std::uint8_t { Missing, Extracted };

// The game pack and the test skin's pack from the source tree over a stand-in base pack, in memory.
struct Content {
  assets::MemoryFileSystem memory;
  std::unique_ptr<assets::VirtualFileSystem> files;
  std::unique_ptr<localization::Catalog> texts;
  std::unique_ptr<ui::Ui> ui;

  explicit Content(DiscArt art = DiscArt::Missing) {
    copyPack(DWE_GAME_PACK, "packs/game");
    copyPack(DWE_SKIN_TEST_PACK, "packs/test_contrast");
    memory.addFile("packs/base/pack.yaml", "id: base\nversion: 0.1.0\nlayer: base\npriority: 0\n");
    if (art == DiscArt::Extracted) {
      addOriginalArt();
    }
    // The engine's own packs and the test skin's mod pack, as the game mounts them.
    const auto location = [this](std::string_view root, assets::PackOrigin origin) {
      return assets::PackLocation{
          .fileSystem = &memory, .root = std::string{root}, .origin = origin};
    };
    const std::vector<assets::PackLocation> locations{
        location("packs/base", assets::PackOrigin::Engine),
        location("packs/game", assets::PackOrigin::Engine),
        location("packs/test_contrast", assets::PackOrigin::Mod)};
    auto mounted = assets::VirtualFileSystem::mount(locations);
    REQUIRE_MESSAGE(mounted.has_value(), mounted.error().message);
    files = std::make_unique<assets::VirtualFileSystem>(std::move(*mounted));
    auto catalog = localization::Catalog::load(*files, "en");
    REQUIRE_MESSAGE(catalog.has_value(), catalog.error().message);
    texts = std::make_unique<localization::Catalog>(std::move(*catalog));
    auto created = ui::Ui::create(ui::UiDesc{.files = files.get(),
                                             .texts = texts.get(),
                                             .width = 1280,
                                             .height = 720,
                                             .clock = {},
                                             .scripts = {},
                                             .cursor = {}});
    REQUIRE_MESSAGE(created.has_value(), created.error().message);
    ui = std::move(*created);
  }

  // Blank stand-ins, of the disc's sizes, for the images dwx extracts that the original skin draws
  // from.
  void addOriginalArt() {
    struct Stand {
      std::string_view path;
      std::uint32_t width;
      std::uint32_t height;
    };
    for (const Stand& image :
         {Stand{.path = "texture/etcdat/system_w.png", .width = 256, .height = 128},
          Stand{.path = "texture/etcdat/fi_info.png", .width = 256, .height = 64},
          Stand{.path = "texture/etcdat/sboy.png", .width = 256, .height = 256},
          Stand{.path = "texture/etcdat/bi_in.png", .width = 256, .height = 64},
          Stand{.path = "texture/etcdat/feel_ef.png", .width = 256, .height = 64},
          Stand{.path = "texture/etcdat/btlcomnd.png", .width = 256, .height = 64},
          Stand{.path = "texture/etcna/title2.png", .width = 320, .height = 240},
          Stand{.path = "texture/etcna/title256.png", .width = 320, .height = 256},
          Stand{.path = "texture/stddat/time.png", .width = 66, .height = 29},
          Stand{.path = "texture/stddat/stdtim/002.png", .width = 256, .height = 120},
          Stand{.path = "texture/stddat/stdtim/003.png", .width = 256, .height = 256},
          Stand{.path = "texture/stddat/taisen1.png", .width = 256, .height = 256},
          Stand{.path = "texture/stddat/taisen2.png", .width = 128, .height = 144},
          Stand{.path = "texture/stddat/16taisen.png", .width = 256, .height = 256},
          Stand{.path = "map/trai00/texture4/001.png", .width = 256, .height = 256}}) {
      const assets::Image blank{
          .width = image.width,
          .height = image.height,
          .pixels = std::vector<std::byte>(std::size_t{image.width} * image.height * 4)};
      auto png = assets::encodePng(blank);
      REQUIRE_MESSAGE(png.has_value(), png.error().message);
      memory.addFile(std::filesystem::path{"packs/base"} / image.path, *png);
    }
  }

  void copyPack(const std::filesystem::path& folder, const std::filesystem::path& into) {
    for (const auto& entry : std::filesystem::recursive_directory_iterator{folder}) {
      if (!entry.is_regular_file()) {
        continue;
      }
      std::ifstream stream{entry.path(), std::ios::binary};
      const std::string bytes{std::istreambuf_iterator<char>{stream},
                              std::istreambuf_iterator<char>{}};
      memory.addFile(into / entry.path().lexically_relative(folder), bytes);
    }
  }

  [[nodiscard]] ui::UiValue published() const { return ui->setting(ui::UiSkinSetting); }

  // Loads one of the game pack's documents, hidden, as the game does at start.
  void load(std::string_view name) const {
    auto asset = assets::AssetId::parse("ui/" + std::string{name} + "/document");
    REQUIRE_MESSAGE(asset.has_value(), asset.error().message);
    auto loaded = ui->loadDocument(name, *asset);
    REQUIRE_MESSAGE(loaded.has_value(), loaded.error().message);
  }

  // The skin picker's row of a skin: the skins the player can pick, in their order, from 1. A
  // hidden skin (the modern base) has no row.
  [[nodiscard]] std::string rowOf(std::string_view skin) const {
    const auto offered = ui->skins().offered();
    const auto found = std::ranges::find(offered, skin);
    REQUIRE(found != offered.end());
    return std::to_string(std::distance(offered.begin(), found) + 1);
  }
};

} // namespace dwe::app::testing
