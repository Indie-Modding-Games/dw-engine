#pragma once

#include <FileSystem.hpp>
#include <LocalizationCatalog.hpp>
#include <VirtualFileSystem.hpp>

#include <doctest/doctest.h>

#include <filesystem>
#include <memory>
#include <string_view>
#include <utility>
#include <vector>

#include "source_files.hpp"

namespace dwe::ui::fixture {

// The game pack's texts in a language, the ones the player sees.
struct GameTexts {
  assets::MemoryFileSystem memory;
  std::unique_ptr<assets::VirtualFileSystem> files;
  std::unique_ptr<localization::Catalog> catalog;

  explicit GameTexts(std::string_view language) {
    copyFiles(memory, teamPack(), "packs/game/localization", "game/localization");
    memory.addFile("game/pack.yaml", "id: game\nversion: 1.0.0\nlayer: base\n");
    auto mounted =
        assets::VirtualFileSystem::mount(memory, std::vector<std::filesystem::path>{"game"});
    REQUIRE_MESSAGE(mounted.has_value(), mounted.error().message);
    files = std::make_unique<assets::VirtualFileSystem>(std::move(*mounted));
    auto loaded = localization::Catalog::load(*files, language);
    REQUIRE_MESSAGE(loaded.has_value(), loaded.error().message);
    catalog = std::make_unique<localization::Catalog>(std::move(*loaded));
  }
};

} // namespace dwe::ui::fixture
