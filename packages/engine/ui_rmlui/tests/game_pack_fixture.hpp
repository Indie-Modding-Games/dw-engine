#pragma once

// The team's game pack from the source tree, with white stand-ins for the drawings dwx extracts,
// and one of its documents shown at 1280x720: what the tests of the game's menus share.

#include <ActionMap.hpp>
#include <FileSystem.hpp>
#include <InputKeys.hpp>
#include <InputState.hpp>
#include <LocalizationCatalog.hpp>
#include <PlatformEvents.hpp>
#include <RmlUiBackend.hpp>
#include <Ui.hpp>
#include <VirtualFileSystem.hpp>

#include <doctest/doctest.h>
#include <lodepng.h>

#include <array>
#include <cstddef>
#include <filesystem>
#include <format>
#include <functional>
#include <map>
#include <memory>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "source_files.hpp"

namespace dwe::ui::fixture {

inline std::vector<std::byte> whitePng(unsigned width, unsigned height) {
  const std::vector<unsigned char> pixels(std::size_t{width} * height * 4, 255);
  std::vector<unsigned char> png;
  REQUIRE(lodepng::encode(png, pixels, width, height) == 0);
  const auto* begin = reinterpret_cast<const std::byte*>(png.data());
  return {begin, begin + png.size()};
}

// An indexed stand-in with four palettes of 16 colours and its metadata (an image dwx extracts
// with its palettes, apps/docs/architecture/ui.md), which a skin's sprite sheet with a palette
// needs.
inline std::vector<std::byte> indexedPng(unsigned width, unsigned height) {
  lodepng::State state;
  state.info_raw.colortype = LCT_PALETTE;
  state.info_raw.bitdepth = 8;
  state.info_png.color.colortype = LCT_PALETTE;
  state.info_png.color.bitdepth = 8;
  state.encoder.auto_convert = 0;
  for (unsigned colour = 0; colour < 16; ++colour) {
    const auto grey = static_cast<unsigned char>(colour * 16);
    lodepng_palette_add(&state.info_png.color, grey, grey, grey, 255);
    lodepng_palette_add(&state.info_raw, grey, grey, grey, 255);
  }
  const std::vector<unsigned char> pixels(std::size_t{width} * height, 1);
  std::vector<unsigned char> png;
  REQUIRE(lodepng::encode(png, pixels, width, height, state) == 0);
  const auto* begin = reinterpret_cast<const std::byte*>(png.data());
  return {begin, begin + png.size()};
}

inline std::string indexedMeta(unsigned width, unsigned height) {
  std::string meta =
      std::format("mode: indexed4\nwidth: {}\nheight: {}\npng: indexed\npng_palette: 0\n"
                  "palettes:\n",
                  width, height);
  for (int palette = 0; palette < 4; ++palette) {
    meta +=
        "- \"0000 ffff ffff ffff ffff ffff ffff ffff ffff ffff ffff ffff ffff ffff ffff ffff\"\n";
  }
  return meta;
}

// The drawings dwx extracts that the original skin draws its sprites from, at their sizes on the
// disc: the skin is offered only when the packs have them.
struct ArtStandIn {
  std::string_view path;
  unsigned width;
  unsigned height;
};

inline constexpr std::array<ArtStandIn, 14> OriginalArt{{
    {.path = "texture/etcdat/system_w.png", .width = 256, .height = 128},
    {.path = "texture/etcdat/fi_info.png", .width = 256, .height = 64},
    {.path = "texture/etcdat/sboy.png", .width = 256, .height = 256},
    {.path = "texture/etcdat/bi_in.png", .width = 256, .height = 64},
    {.path = "texture/etcdat/feel_ef.png", .width = 256, .height = 64},
    {.path = "texture/etcdat/btlcomnd.png", .width = 256, .height = 64},
    {.path = "texture/etcna/title2.png", .width = 320, .height = 240},
    {.path = "texture/etcna/title256.png", .width = 320, .height = 256},
    {.path = "texture/stddat/time.png", .width = 66, .height = 29},
    {.path = "texture/stddat/stdtim/002.png", .width = 256, .height = 120},
    {.path = "texture/stddat/stdtim/003.png", .width = 256, .height = 256},
    {.path = "texture/stddat/taisen1.png", .width = 256, .height = 256},
    {.path = "texture/stddat/taisen2.png", .width = 128, .height = 144},
    {.path = "texture/stddat/16taisen.png", .width = 256, .height = 256},
}};

// The team pack from the source tree and a stand-in base pack, in memory, built once.
inline const assets::MemoryFileSystem& packsInMemory() {
  static const std::unique_ptr<assets::MemoryFileSystem> packs = [] {
    auto memory = std::make_unique<assets::MemoryFileSystem>(teamPack());
    memory->addFile("packs/base/pack.yaml", "id: base\nversion: 0.1.0\nlayer: base\npriority: 0\n");
    // Stand-ins for the drawings dwx extracts, which the original skin needs to be offered.
    for (const ArtStandIn& art : OriginalArt) {
      memory->addFile(std::filesystem::path{"packs/base"} / art.path,
                      whitePng(art.width, art.height));
    }
    memory->addFile("packs/base/map/trai00/texture4/001.png", indexedPng(256, 256));
    memory->addFile("packs/base/map/trai00/texture4/001_meta.yaml", indexedMeta(256, 256));
    return memory;
  }();
  return *packs;
}

// A copy of packsInMemory, mounted.
struct Content {
  assets::MemoryFileSystem memory;
  std::unique_ptr<assets::VirtualFileSystem> files;

  // `edit` may change the pack's files before it is mounted.
  explicit Content(const std::function<void(assets::MemoryFileSystem&)>& edit = {})
      : memory{packsInMemory()} {
    const auto location = [this](std::string_view root) {
      return assets::PackLocation{
          .fileSystem = &memory, .root = std::string{root}, .origin = assets::PackOrigin::Engine};
    };
    if (edit) {
      edit(memory);
    }
    const std::array locations{location("packs/base"), location("packs/game")};
    auto mounted = assets::VirtualFileSystem::mount(locations);
    REQUIRE_MESSAGE(mounted.has_value(), mounted.error().message);
    files = std::make_unique<assets::VirtualFileSystem>(std::move(*mounted));
  }
};

struct Screen {
  static constexpr double FrameSeconds = 1.0 / 60.0;

  Content content;
  localization::Catalog texts;
  double seconds = 0.0;
  std::unique_ptr<Ui> ui;
  input::InputState input{input::defaultActionMap()};

  explicit Screen(std::string_view document, std::string_view language = "en",
                  const std::function<void(assets::MemoryFileSystem&)>& edit = {})
      : content(edit), texts(edit ? catalog(*content.files, language) : packsCatalog(language)) {
    auto made = RmlUiBackend::createUi({.files = content.files.get(),
                                        .texts = &texts,
                                        .width = 1280,
                                        .height = 720,
                                        .clock = [this] { return seconds; },
                                        .scripts = {},
                                        .cursor = {}});
    REQUIRE_MESSAGE(made.has_value(), made.error().message);
    ui = std::move(*made);
    auto id = assets::AssetId::parse(std::format("ui/{}/document", document));
    REQUIRE(id.has_value());
    REQUIRE(ui->loadDocument(document, *id));
  }

  Screen(const Screen&) = delete;
  Screen& operator=(const Screen&) = delete;

  static localization::Catalog catalog(const assets::VirtualFileSystem& files,
                                       std::string_view language) {
    auto loaded = localization::Catalog::load(files, language);
    REQUIRE_MESSAGE(loaded.has_value(), loaded.error().message);
    return std::move(*loaded);
  }

  // The texts of the packs as packsInMemory has them, read once per language: each screen without
  // edits takes a copy.
  static localization::Catalog packsCatalog(std::string_view language) {
    static const Content packs;
    static std::map<std::string, std::unique_ptr<const localization::Catalog>, std::less<>> read;
    auto found = read.find(language);
    if (found == read.end()) {
      found = read.emplace(std::string{language}, std::make_unique<const localization::Catalog>(
                                                      catalog(*packs.files, language)))
                  .first;
    }
    return *found->second;
  }

  // Switches the UI to a skin, as the game does, and tells the documents' logic.
  void skin(std::string_view id) {
    REQUIRE_MESSAGE(ui->setSkin(id), id);
    ui->setSetting("ui_skin", std::string{id});
  }

  // A key pressed for a frame and let go for another.
  void press(platform::KeyCode key) {
    input.handle(platform::KeyChanged{.key = key, .down = true, .repeat = false});
    frames(1);
    input.handle(platform::KeyChanged{.key = key, .down = false, .repeat = false});
    frames(1);
  }

  // A few frames: the documents lay out and fit_text measures what they wrote.
  void frames(int count = 5) {
    for (int frame = 0; frame < count; ++frame) {
      seconds += FrameSeconds;
      ui->tick(input, FrameSeconds);
      input.endTick();
      ui->update();
    }
  }
};

} // namespace dwe::ui::fixture
